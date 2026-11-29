#include "RuntimePaths.hpp"

#if defined(_WIN32)
#include <array>
#include <windows.h>
#endif

namespace workbench {
namespace {

namespace fs = std::filesystem;

fs::path executablePath() {
#if defined(__linux__)
  std::error_code error;
  return fs::read_symlink("/proc/self/exe", error);
#elif defined(_WIN32)
  std::array<wchar_t, 32768> path{};
  const DWORD length = GetModuleFileNameW(nullptr, path.data(),
                                         static_cast<DWORD>(path.size()));
  if (length > 0 && length < path.size()) {
    return fs::path(path.data(), path.data() + length);
  }
#endif
  return {};
}

} // namespace

std::vector<fs::path> executableResourceDirectories(const fs::path &directory) {
  const auto executable = executablePath();
  if (executable.empty()) {
    return {};
  }
  const auto root = executable.parent_path();
  return {root / directory,
          (root / ENIGMA_INSTALL_RESOURCE_DIR / directory).lexically_normal(),
          root.parent_path() / directory};
}

} // namespace workbench
