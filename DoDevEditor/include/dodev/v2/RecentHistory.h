#pragma once
#include <algorithm>
#include <dodev/v2/Utf8Path.h>
#include <filesystem>
#include <string>
#include <vector>

namespace dodev::v2 {
using RecentPaths = std::vector<std::string>;
inline constexpr std::size_t recentPathLimit = 20;

// Keep absolute UTF-8 paths, newest first. Do not probe old paths: removable
// drives and network folders may be temporarily offline.
inline std::string recentPathKey(const std::filesystem::path &path) {
  if (path.empty())
    return {};
  auto normal = std::filesystem::absolute(path).lexically_normal();
  if (normal.filename().empty() && normal != normal.root_path())
    normal = normal.parent_path();
  auto key = pathToUtf8(normal);
  if (key.find('\0') != std::string::npos)
    return {};
  return key;
}
inline bool rememberRecentPath(RecentPaths &paths,
                               const std::filesystem::path &path) {
  auto key = recentPathKey(path);
  if (key.empty() || (!paths.empty() && paths.front() == key))
    return false;
  paths.erase(std::remove(paths.begin(), paths.end(), key), paths.end());
  paths.insert(paths.begin(), std::move(key));
  if (paths.size() > recentPathLimit)
    paths.resize(recentPathLimit);
  return true;
}
} // namespace dodev::v2
