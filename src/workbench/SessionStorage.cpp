#include "SessionStorage.hpp"

#include "Layout.hpp"

#include <algorithm>
#include <chrono>
#include <cstdlib>
#include <fstream>
#include <locale>
#include <sstream>
#include <stdexcept>
#include <string_view>

#if defined(_WIN32)
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#endif

namespace workbench {
namespace {

namespace fs = std::filesystem;

constexpr std::string_view version = "ENIGMA-SESSION/1";
constexpr std::size_t maxRecordSize = 2048;

bool validSnapshot(const SessionSnapshot &snapshot) {
  const auto &key = snapshot.key;
  const auto contact = [](int value) { return value >= 0 && value < 26; };
  if (snapshot.window.width <= 0 || snapshot.window.height <= 0 ||
      snapshot.plaintext.size() > enigma::messageLimit ||
      !std::ranges::all_of(snapshot.plaintext, [](char c) { return c >= 'A' && c <= 'Z'; }) ||
      !std::ranges::all_of(key.starts, contact) || !std::ranges::all_of(key.rings, contact) ||
      key.reflectorIndex < 0 ||
      static_cast<std::size_t>(key.reflectorIndex) >= enigma::reflectorNames.size() ||
      !std::ranges::all_of(key.rotorTypes, [](int model) {
        return model >= 0 && static_cast<std::size_t>(model) < enigma::rotorNames.size();
      })) {
    return false;
  }
  try {
    enigma::makeMachine(key);
  } catch (const std::invalid_argument &) {
    return false;
  }
  return true;
}

template <typename... Values>
bool readField(std::istream &stream, std::string_view name, Values &...values) {
  std::string label;
  return (stream >> label) && label == name && static_cast<bool>((stream >> ... >> values));
}

template <std::size_t Size>
bool readArray(std::istream &stream, std::string_view name, std::array<int, Size> &values) {
  return readField(stream, name) && std::ranges::all_of(values, [&](int &value) {
    return static_cast<bool>(stream >> value);
  });
}

SessionLoad parseSnapshot(std::string contents) {
  constexpr SessionLoad corrupt{SessionLoadStatus::Corrupt, {}};
  if (!contents.ends_with('\n')) {
    return corrupt;
  }
  std::istringstream stream(std::move(contents));
  stream.imbue(std::locale::classic());
  std::string header;
  std::getline(stream, header);
  if (header.ends_with('\r')) {
    header.pop_back();
  }
  if (header != version) {
    return header.starts_with("ENIGMA-SESSION/")
               ? SessionLoad{SessionLoadStatus::Unsupported, {}} : corrupt;
  }

  SessionSnapshot snapshot;
  auto &key = snapshot.key;
  int muted = 0;
  std::size_t leads = 0;
  if (!readField(stream, "window", snapshot.window.width, snapshot.window.height) ||
      !readField(stream, "muted", muted) || (muted != 0 && muted != 1) ||
      !readField(stream, "rotors", key.rotorCount) ||
      !readArray(stream, "models", key.rotorTypes) || !readArray(stream, "starts", key.starts) ||
      !readArray(stream, "rings", key.rings) || !readField(stream, "reflector", key.reflectorIndex) ||
      !readField(stream, "plugs", leads) || leads > enigma::plugLimit) {
    return corrupt;
  }
  snapshot.muted = muted != 0;
  for (std::size_t i = 0; i < leads; ++i) {
    int first = 0;
    int second = 0;
    if (!(stream >> first >> second)) {
      return corrupt;
    }
    key.plugPairs.emplace_back(first, second);
  }
  if (!readField(stream, "plaintext") || stream.get() != ' ' ||
      !std::getline(stream, snapshot.plaintext) || stream.peek() != std::char_traits<char>::eof()) {
    return corrupt;
  }
  if (snapshot.plaintext.ends_with('\r')) {
    snapshot.plaintext.pop_back();
  }
  return validSnapshot(snapshot) ? SessionLoad{SessionLoadStatus::Restored, std::move(snapshot)}
                                 : corrupt;
}

std::string formatSnapshot(const SessionSnapshot &snapshot) {
  const auto &key = snapshot.key;
  std::ostringstream stream;
  stream.imbue(std::locale::classic());
  stream << version << '\n'
         << "window " << snapshot.window.width << ' ' << snapshot.window.height << '\n'
         << "muted " << snapshot.muted << '\n'
         << "rotors " << key.rotorCount << '\n';
  const auto writeArray = [&](std::string_view name, const auto &values) {
    stream << name;
    for (const int value : values) {
      stream << ' ' << value;
    }
    stream << '\n';
  };
  writeArray("models", key.rotorTypes);
  writeArray("starts", key.starts);
  writeArray("rings", key.rings);
  stream << "reflector " << key.reflectorIndex << '\n'
         << "plugs " << key.plugPairs.size();
  for (const auto &[first, second] : key.plugPairs) {
    stream << ' ' << first << ' ' << second;
  }
  stream << "\nplaintext " << snapshot.plaintext << '\n';
  return stream.str();
}

fs::path stagingDirectory(const fs::path &parent) {
  const auto stamp = std::chrono::steady_clock::now().time_since_epoch().count();
  for (int attempt = 0; attempt < 8; ++attempt) {
    auto path = parent / ("session-tmp-" + std::to_string(stamp) + '-' + std::to_string(attempt));
    std::error_code error;
    if (fs::create_directory(path, error)) {
#ifndef _WIN32
      fs::permissions(path, fs::perms::owner_all, error);
      if (error) {
        fs::remove(path, error);
        return {};
      }
#endif
      return path;
    }
  }
  return {};
}

} // namespace

std::filesystem::path savedSessionPath() {
#if defined(_WIN32)
  const DWORD size = GetEnvironmentVariableW(L"LOCALAPPDATA", nullptr, 0);
  if (size == 0) {
    return {};
  }
  std::wstring local(size, L'\0');
  const DWORD length = GetEnvironmentVariableW(L"LOCALAPPDATA", local.data(), size);
  if (length == 0 || length >= size) {
    return {};
  }
  local.resize(length);
  const fs::path root(local);
#elif defined(__APPLE__)
  const auto *home = std::getenv("HOME");
  const fs::path root = home ? fs::path(home) / "Library" / "Application Support" : fs::path{};
#else
  const auto *config = std::getenv("XDG_CONFIG_HOME");
  fs::path root = config ? config : "";
  if (!root.is_absolute()) {
    const auto *home = std::getenv("HOME");
    root = home ? fs::path(home) / ".config" : fs::path{};
  }
#endif
  return root.is_absolute() ? root / "Enigma" / "session.txt" : fs::path{};
}

SessionWindowSize fitSessionWindow(SessionWindowSize requested, SessionWindowSize workArea) {
  const int maxWidth = std::max(minimumWidth, workArea.width > 0 ? workArea.width : defaultWidth);
  const int maxHeight = std::max(minimumHeight, workArea.height > 0 ? workArea.height : defaultHeight);
  return {std::clamp(requested.width, minimumWidth, maxWidth),
          std::clamp(requested.height, minimumHeight, maxHeight)};
}

SessionLoad loadSavedSession(const std::filesystem::path &path) {
  constexpr SessionLoad unavailable{SessionLoadStatus::Unavailable, {}};
  if (path.empty()) {
    return unavailable;
  }
  std::error_code error;
  const auto status = fs::status(path, error);
  if (status.type() == fs::file_type::not_found) {
    return {SessionLoadStatus::Missing, {}};
  }
  if (error || !fs::is_regular_file(status)) {
    return unavailable;
  }
  std::ifstream stream(path, std::ios::binary);
  if (!stream) {
    return unavailable;
  }
  std::string contents(maxRecordSize + 1, '\0');
  stream.read(contents.data(), static_cast<std::streamsize>(contents.size()));
  contents.resize(static_cast<std::size_t>(stream.gcount()));
  if (stream.bad() || (stream.fail() && !stream.eof())) {
    return unavailable;
  }
  if (contents.size() > maxRecordSize) {
    return {SessionLoadStatus::Corrupt, {}};
  }
  return parseSnapshot(std::move(contents));
}

bool writeSavedSession(const std::filesystem::path &path, const SessionSnapshot &snapshot) {
  if (path.empty() || !validSnapshot(snapshot)) {
    return false;
  }
  const auto contents = formatSnapshot(snapshot);
  std::error_code error;
  fs::create_directories(path.parent_path(), error);
  if (error) {
    return false;
  }
  const auto directory = stagingDirectory(path.parent_path());
  if (directory.empty()) {
    return false;
  }
  const auto temporary = directory / "session.txt";
  std::ofstream stream(temporary, std::ios::binary);
  stream << contents;
  stream.close();
  bool written = static_cast<bool>(stream);
#ifndef _WIN32
  if (written) {
    fs::permissions(temporary, fs::perms::owner_read | fs::perms::owner_write, error);
    written = !error;
  }
#endif
  if (written) {
    fs::rename(temporary, path, error);
    written = !error;
  }
  fs::remove(temporary, error);
  fs::remove(directory, error);
  return written;
}

bool clearSavedSession(const std::filesystem::path &path) {
  if (path.empty()) {
    return false;
  }
  std::error_code error;
  const auto status = fs::symlink_status(path, error);
  if (status.type() == fs::file_type::not_found) {
    return true;
  }
  if (error || (!fs::is_regular_file(status) && !fs::is_symlink(status))) {
    return false;
  }
  fs::remove(path, error);
  return !error;
}

} // namespace workbench
