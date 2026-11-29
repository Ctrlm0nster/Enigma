#!/usr/bin/env python3

import argparse
import csv
import json
import os
import re
import subprocess
import sys
from collections import Counter
from concurrent.futures import ThreadPoolExecutor
from pathlib import Path
from typing import NamedTuple


ROOT = Path(__file__).resolve().parent.parent
DATABASE = Path("build/mise/compile_commands.json")
BASELINE = ROOT / "tools/clang-tidy-baseline.tsv"
PROJECT_DIRS = ("include", "src", "test")
CHECK_PREFIXES = ("bugprone-", "clang-analyzer-", "performance-")
CHECKS = "-*," + ",".join(f"{prefix}*" for prefix in CHECK_PREFIXES)
CLANG_TIDY_VERSION = "23.1.4"
BASELINE_CONFIG = ["clang-tidy", CLANG_TIDY_VERSION, DATABASE.as_posix(),
                   CHECKS, *PROJECT_DIRS]
BASELINE_COLUMNS = ["file", "check", "message", "source", "count"]
WARNING = re.compile(r"^(.+):(\d+):(\d+): warning: (.+) \[([^\]]+)\]$", re.MULTILINE)
CATCH2_REGISTRAR = re.compile(r"\bdummyUser\d+\b")


class Fingerprint(NamedTuple):
    file: str
    check: str
    message: str
    source: str


class WarningLocation(NamedTuple):
    file: str
    line: int
    column: int
    check: str
    message: str


def project_path(path):
    try:
        relative = path.resolve().relative_to(ROOT)
    except ValueError:
        return None
    return relative if relative.parts and relative.parts[0] in PROJECT_DIRS else None


def project_sources():
    with (ROOT / DATABASE).open(encoding="utf-8") as database:
        commands = json.load(database)
    sources = set()
    for command in commands:
        source = project_path(Path(command["directory"]) / command["file"])
        if source and source.suffix == ".cpp":
            sources.add(source)

    expected = {path.relative_to(ROOT) for directory in ("src", "test")
                for path in (ROOT / directory).rglob("*.cpp")}
    if missing := expected - sources:
        files = ", ".join(sorted(path.as_posix() for path in missing))
        raise ValueError(f"Compile database is missing project sources: {files}. "
                         "Configure Workbench and tests with mise run configure.")
    return sorted(sources)


def clang_tidy_command():
    version_info = subprocess.check_output(["clang-tidy", "--version"], text=True)
    version = re.search(r"\bversion (\d+\.\d+\.\d+)\b", version_info)
    if not version or version[1] != CLANG_TIDY_VERSION:
        found = version[1] if version else version_info.strip()
        raise ValueError(f"Expected clang-tidy {CLANG_TIDY_VERSION}, found {found}. "
                         "Use mise run tidy to get the pinned analyzer.")

    header_filter = f"^{re.escape(str(ROOT))}/({'|'.join(PROJECT_DIRS)})/"
    return ["clang-tidy", "-p", str(ROOT / DATABASE.parent), "--config={}",
            f"--checks={CHECKS}", f"--header-filter={header_filter}",
            "--use-color=false", "--quiet"]


def analyze(source, command):
    result = subprocess.run([*command, str(ROOT / source)], cwd=ROOT, text=True,
                            stdout=subprocess.PIPE, stderr=subprocess.STDOUT,
                            env={**os.environ, "LC_ALL": "C"})
    if result.returncode:
        raise ValueError(f"clang-tidy failed for {source} ({result.returncode})\n{result.stdout}")

    warnings = set()
    for file, line, column, message, check in WARNING.findall(result.stdout):
        relative = project_path(Path(file))
        if relative and check.startswith(CHECK_PREFIXES):
            warnings.add(WarningLocation(relative.as_posix(), int(line), int(column),
                                         check, message.replace(f"{ROOT}/", "")))
    return warnings


def fingerprint(location, source_line):
    source = " ".join(source_line.split())
    message = location.message
    if (location.file.startswith("test/") and source.startswith("TEST_CASE")
            and location.check == "bugprone-throwing-static-initialization"):
        # Catch2 appends the source line to its registrar name with CATCH_CONFIG_NO_COUNTER.
        message = CATCH2_REGISTRAR.sub("dummyUser", message)
    return Fingerprint(location.file, location.check, message, source)


def collect_warnings():
    command = clang_tidy_command()
    sources = project_sources()
    print(f"clang-tidy {CLANG_TIDY_VERSION} on {len(sources)} translation units from {DATABASE}",
          flush=True)
    locations = set()
    with ThreadPoolExecutor(max_workers=4) as workers:
        for result in workers.map(lambda source: analyze(source, command), sources):
            locations.update(result)

    source_lines = {}
    warnings = []
    for location in sorted(locations):
        if location.file not in source_lines:
            path = ROOT / location.file
            source_lines[location.file] = path.read_text(encoding="utf-8").splitlines()
        source_line = source_lines[location.file][location.line - 1]
        warnings.append((fingerprint(location, source_line), location))
    return warnings


def load_baseline():
    with BASELINE.open(encoding="utf-8", newline="") as file:
        rows = csv.reader(file, delimiter="\t")
        if next(rows, None) != BASELINE_CONFIG or next(rows, None) != BASELINE_COLUMNS:
            raise ValueError(f"{BASELINE.name} has a different analyzer configuration.")
        baseline = Counter()
        for filepath, check, message, source, count in rows:
            fingerprint = Fingerprint(filepath, check, message, source)
            if fingerprint in baseline or int(count) < 1:
                raise ValueError(f"Invalid baseline entry for {filepath} [{check}]")
            baseline[fingerprint] = int(count)
        return baseline


def write_baseline(warnings):
    counts = Counter(fingerprint for fingerprint, _ in warnings)
    with BASELINE.open("w", encoding="utf-8", newline="") as file:
        rows = csv.writer(file, delimiter="\t", lineterminator="\n")
        rows.writerow(BASELINE_CONFIG)
        rows.writerow(BASELINE_COLUMNS)
        for fingerprint, count in sorted(counts.items()):
            rows.writerow([*fingerprint, count])
    print(f"Recorded {len(warnings)} warnings in {BASELINE.relative_to(ROOT)}.")


def compare(warnings, baseline):
    new = 0
    for fingerprint, location in warnings:
        if baseline[fingerprint] > 0:
            baseline[fingerprint] -= 1
            continue
        print(f"{location.file}:{location.line}:{location.column}: warning: "
              f"{location.message} [{location.check}]")
        new += 1
    print(f"clang-tidy: {new} new, {len(warnings) - new} baseline, "
          f"{baseline.total()} baseline occurrences absent.")
    return 1 if new else 0


def main():
    parser = argparse.ArgumentParser(description="Check project warnings against the clang-tidy baseline.")
    parser.add_argument("--write-baseline", action="store_true", help="Record the currently observed warnings.")
    args = parser.parse_args()
    try:
        baseline = None if args.write_baseline else load_baseline()
        warnings = collect_warnings()
        if baseline is None:
            write_baseline(warnings)
            return 0
        return compare(warnings, baseline)
    except (OSError, ValueError, subprocess.CalledProcessError) as error:
        print(f"clang-tidy: {error}", file=sys.stderr)
        return 2


if __name__ == "__main__":
    sys.exit(main())
