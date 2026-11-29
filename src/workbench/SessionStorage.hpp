#pragma once

#include "EnigmaSettings.hpp"

#include <filesystem>
#include <optional>
#include <string>

namespace workbench {

struct SessionWindowSize {
  int width;
  int height;

  bool operator==(const SessionWindowSize &) const = default;
};

struct SessionSnapshot {
  enigma::MachineSettings key;
  std::string plaintext;
  SessionWindowSize window{0, 0};
  bool muted = false;

  bool operator==(const SessionSnapshot &) const = default;
};

enum class SessionLoadStatus { Missing, Restored, Corrupt, Unsupported, Unavailable };

struct SessionLoad {
  SessionLoadStatus status;
  std::optional<SessionSnapshot> snapshot;
};

std::filesystem::path savedSessionPath();
SessionWindowSize fitSessionWindow(SessionWindowSize requested, SessionWindowSize workArea);
SessionLoad loadSavedSession(const std::filesystem::path &path);
bool writeSavedSession(const std::filesystem::path &path, const SessionSnapshot &snapshot);
bool clearSavedSession(const std::filesystem::path &path);

} // namespace workbench
