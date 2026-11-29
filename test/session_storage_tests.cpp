#include "bombe/DecipherInput.hpp"
#include "workbench/Session.hpp"
#include "workbench/SessionStorage.hpp"

#include <catch2/catch_test_macros.hpp>
#include <chrono>
#include <filesystem>
#include <fstream>
#include <iterator>

namespace {

namespace fs = std::filesystem;
using namespace workbench;

struct TestConfig {
  fs::path directory;

  TestConfig() {
    const auto prefix = "enigma-session-test-" +
        std::to_string(std::chrono::steady_clock::now().time_since_epoch().count());
    const auto root = fs::temp_directory_path();
    for (int i = 0; i < 8; ++i) {
      auto candidate = root / (prefix + '-' + std::to_string(i));
      if (fs::create_directory(candidate)) {
        directory = std::move(candidate);
        break;
      }
    }
    REQUIRE_FALSE(directory.empty());
  }

  ~TestConfig() {
    std::error_code error;
    fs::remove_all(directory, error);
  }

  fs::path file() const { return directory / "Enigma" / "session.txt"; }
};

std::string contentsOf(const fs::path &path) {
  std::ifstream stream(path, std::ios::binary);
  return {std::istreambuf_iterator<char>(stream), {}};
}

void put(const fs::path &path, std::string_view contents) {
  fs::create_directories(path.parent_path());
  std::ofstream stream(path, std::ios::binary);
  stream << contents;
  stream.close();
  REQUIRE(stream.good());
}

} // namespace

TEST_CASE("Saved Workbench session restores the tape, stored rotor slots and preferences",
          "[workbench][storage]") {
  const TestConfig config;
  Session original;
  auto key = bombe::parseSettings("MQKZS", "03 02 05 22 15", "AZ BY CR");
  key.rotorTypes = {8, 6, 1, 3, 9};
  key.reflectorIndex = 4;
  original.applySettings(key);
  REQUIRE(original.paste("Tide change tonight.") == 17);
  REQUIRE(original.setRotorCount(3));
  const SessionSnapshot snapshot{original.settings(), original.input(), {1550, 947}, true};
  REQUIRE(writeSavedSession(config.file(), snapshot));

  const auto loaded = loadSavedSession(config.file());
  REQUIRE(loaded.status == SessionLoadStatus::Restored);
  REQUIRE(loaded.snapshot == snapshot);
  CHECK(contentsOf(config.file()).find(original.output()) == std::string::npos);
#ifndef _WIN32
  const auto permissions = fs::status(config.file()).permissions();
  CHECK((permissions & (fs::perms::group_all | fs::perms::others_all)) == fs::perms::none);
#endif

  Session reopened;
  reopened.restore(loaded.snapshot->key, loaded.snapshot->plaintext);
  CHECK(reopened.settings() == original.settings());
  CHECK(reopened.input() == original.input());
  CHECK(reopened.output() == original.output());
  REQUIRE(reopened.trace());
  REQUIRE(original.trace());
  CHECK(reopened.trace()->rotorForward == original.trace()->rotorForward);
  CHECK(reopened.trace()->rotorBackward == original.trace()->rotorBackward);
  REQUIRE(reopened.setRotorCount(5));
  CHECK(reopened.settings() == key);

  const SessionSnapshot next{reopened.settings(), {}, {1080, 720}, false};
  REQUIRE(writeSavedSession(config.file(), next));
  CHECK(loadSavedSession(config.file()).snapshot == next);
}

TEST_CASE("Saved Workbench session rejects corrupt and unsupported records",
          "[workbench][storage]") {
  const TestConfig config;
  const SessionSnapshot snapshot{Session{}.settings(), "ABC", {1400, 900}, true};
  REQUIRE(writeSavedSession(config.file(), snapshot));
  const auto valid = contentsOf(config.file());
  auto record = valid;
  auto expected = SessionLoadStatus::Corrupt;
  const auto replace = [&](std::string_view before, std::string_view after) {
    const auto index = record.find(before);
    REQUIRE(index != std::string::npos);
    record.replace(index, before.size(), after);
  };
  SECTION("Interrupted file") { record.pop_back(); }
  SECTION("Missing field") { replace("muted 1\n", ""); }
  SECTION("Unknown rotor in an inactive slot") { replace("models 0 1 2 3 4", "models 0 1 2 3 99"); }
  SECTION("Ring setting out of range") { replace("rings 0 0 0 0 0", "rings 0 0 0 26 0"); }
  SECTION("Invalid reflector") { replace("reflector 1", "reflector 99"); }
  SECTION("Repeated plugboard socket") { replace("plugs 2 0 25 1 24", "plugs 2 0 25 0 24"); }
  SECTION("Invalid window size") { replace("window 1400 900", "window 0 900"); }
  SECTION("Invalid sound preference") { replace("muted 1", "muted 2"); }
  SECTION("Unnormalized message") { replace("plaintext ABC", "plaintext A bC"); }
  SECTION("Message exceeds the tape limit") {
    replace("plaintext ABC", "plaintext " + std::string(enigma::messageLimit + 1, 'A'));
  }
  SECTION("Oversized file") { record = std::string(3000, 'A') + '\n'; }
  SECTION("Older version") {
    replace("ENIGMA-SESSION/1", "ENIGMA-SESSION/0");
    expected = SessionLoadStatus::Unsupported;
  }
  SECTION("Future version") {
    replace("ENIGMA-SESSION/1", "ENIGMA-SESSION/9");
    expected = SessionLoadStatus::Unsupported;
  }
  put(config.file(), record);
  const auto loaded = loadSavedSession(config.file());
  CHECK(loaded.status == expected);
  CHECK_FALSE(loaded.snapshot.has_value());
}

TEST_CASE("Saved Workbench session keeps prior data through a failed write and clears on request",
          "[workbench][storage]") {
  const TestConfig config;
  CHECK(loadSavedSession(config.file()).status == SessionLoadStatus::Missing);
  const SessionSnapshot original{Session{}.settings(), "WEATHER", {1320, 840}, false};
  REQUIRE(writeSavedSession(config.file(), original));
  const auto record = contentsOf(config.file());

  auto invalid = original;
  invalid.key.starts.back() = 40;
  CHECK_FALSE(writeSavedSession(config.file(), invalid));
  CHECK(contentsOf(config.file()) == record);

  put(config.file().parent_path() / "session-tmp-interrupted" / "session.txt", "ENIGMA-SESSION/1\nwindow");
  CHECK(loadSavedSession(config.file()).snapshot == original);

  const auto blocked = config.directory / "blocked.txt";
  put(blocked / "marker", "KEEP");
  CHECK_FALSE(writeSavedSession(blocked, original));
  CHECK_FALSE(clearSavedSession(blocked));
  CHECK(contentsOf(blocked / "marker") == "KEEP");

  REQUIRE(clearSavedSession(config.file()));
  CHECK(clearSavedSession(config.file()));
  CHECK(loadSavedSession(config.file()).status == SessionLoadStatus::Missing);
}

TEST_CASE("Saved window dimensions fit the current work area", "[workbench][storage]") {
  CHECK(fitSessionWindow({3440, 1440}, {1920, 1040}) == SessionWindowSize{1920, 1040});
  CHECK(fitSessionWindow({300, 700}, {1920, 1080}) == SessionWindowSize{1080, 720});
  CHECK(fitSessionWindow({1300, 800}, {800, 600}) == SessionWindowSize{1080, 720});
  CHECK(fitSessionWindow({2500, 1600}, {0, 0}) == SessionWindowSize{1320, 840});
}
