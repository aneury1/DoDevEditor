#pragma once
#include <dodev/v2/CoreSettings.h>
#include <dodev/v2/Discovery.h>
#include <dodev/v2/Host.h>
namespace dodev::v2 {
// No editor GUI dependency. Only explicitly enabled manifests are restored.
std::vector<PluginCandidate>
pluginCandidates(const CoreSettings &, const Host &,
                 const std::vector<fs::path> &defaultRoots);
bool setPluginEnabled(Host &, CoreSettings &, const PluginCandidate &,
                      bool enabled, std::string &error);
std::vector<std::string> restoreEnabledPlugins(Host &, CoreSettings &);
} // namespace dodev::v2
