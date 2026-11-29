#pragma once
#include <filesystem>
#include <vector>
namespace dodev::v2 {
struct WorkspaceEntry {
  std::filesystem::path path;
  bool directory;
};
// Return immediate children only. Never traverse links, including links outside
// the project.
std::vector<WorkspaceEntry>
workspaceEntries(const std::filesystem::path &root,
                 const std::filesystem::path &directory);
} // namespace dodev::v2
