#include <algorithm>
#include <dodev/v2/PluginPreferences.h>
#include <dodev/v2/Utf8Path.h>
namespace dodev::v2 {
std::vector<PluginCandidate>
pluginCandidates(const CoreSettings &c, const Host &h,
                 const std::vector<fs::path> &defaults) {
  std::map<std::string, PluginCandidate> unique;
  auto add = [&](const fs::path &dir) {
    for (auto &p : discoverPlugins({dir}))
      unique.emplace(p.id, p);
  };
  if (!c.pluginDirectory.empty())
    add(pathFromUtf8(c.pluginDirectory));
  for (auto &root : defaults)
    add(root);
  auto loaded = h.pluginIds();
  for (auto &x : c.enabledPlugins)
    if (std::find(loaded.begin(), loaded.end(), x.first) != loaded.end()) {
      auto manifest = pathFromUtf8(x.second);
      auto candidates = discoverPlugins({manifest.parent_path()});
      auto found = std::find_if(
          candidates.begin(), candidates.end(), [&](const PluginCandidate &p) {
            return p.id == x.first && p.manifest == manifest;
          });
      unique[x.first] = found == candidates.end()
                            ? PluginCandidate{x.first, x.first, manifest}
                            : *found;
    }
  std::vector<PluginCandidate> result;
  for (auto &p : unique)
    result.push_back(p.second);
  return result;
}
bool setPluginEnabled(Host &h, CoreSettings &c, const PluginCandidate &p,
                      bool enabled, std::string &error) {
  auto ids = h.pluginIds();
  bool loaded = std::find(ids.begin(), ids.end(), p.id) != ids.end();
  if (enabled == loaded) {
    if (!enabled)
      c.enabledPlugins.erase(p.id);
    return true;
  }
  if (enabled) {
    std::error_code ec;
    auto manifest = fs::canonical(p.manifest, ec);
    if (ec) {
      error = "Plugin manifest not found: " + p.id;
      return false;
    }
    auto candidates = discoverPlugins({manifest.parent_path()});
    auto found = std::find_if(candidates.begin(), candidates.end(),
                              [&](const PluginCandidate &candidate) {
                                return candidate.id == p.id &&
                                       candidate.manifest == manifest;
                              });
    if (found == candidates.end()) {
      error = "Plugin manifest changed or is incompatible: " + p.id;
      return false;
    }
    if (!h.load(manifest, error))
      return false;
    c.enabledPlugins[p.id] = pathToUtf8(manifest);
  } else {
    if (!h.unload(p.id)) {
      error = "Plugin could not be unloaded: " + p.id +
              " (a callback or background job may still be stopping; retry "
              "shortly)";
      return false;
    }
    c.enabledPlugins.erase(p.id);
  }
  return true;
}
std::vector<std::string> restoreEnabledPlugins(Host &h, CoreSettings &c) {
  auto requested = c.enabledPlugins;
  std::vector<std::string> errors;
  for (auto &p : requested) {
    auto manifest = pathFromUtf8(p.second);
    std::string error;
    if (!setPluginEnabled(h, c, {p.first, p.first, manifest}, true, error)) {
      errors.push_back(error);
      c.enabledPlugins.erase(p.first);
    }
  }
  return errors;
}
} // namespace dodev::v2
