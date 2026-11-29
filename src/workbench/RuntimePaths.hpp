#pragma once

#include <filesystem>
#include <vector>

namespace workbench {

// Search the build tree, the install tree, then the legacy sibling directory.
std::vector<std::filesystem::path> executableResourceDirectories(
    const std::filesystem::path &directory);

} // namespace workbench
