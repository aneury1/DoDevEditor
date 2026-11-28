#pragma once
#include <filesystem>
#include <string>
#include <vector>
namespace dodev::v2 {
struct PluginCandidate {
  std::string id, name;
  std::filesystem::path manifest;
};
std::vector<PluginCandidate> discoverPlugins(
    const std::vector<std::filesystem::path>& roots);
}  // namespace dodev::v2
