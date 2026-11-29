#include <dodev/v2/PluginPreferences.h>
#include <dodev/v2/Utf8Path.h>
#include <iostream>
#include <stdexcept>
using namespace dodev::v2;
#define CHECK(x)                                                               \
  if (!(x))                                                                    \
  throw std::runtime_error(#x)
int main(int argc, char **argv) {
  try {
    if (argc != 3)
      return 2;
    fs::path src = argv[1], root = argv[2];
    fs::remove_all(root);
    fs::create_directories(root / "custom plugins");
    auto folder = root / "custom plugins" / "hello";
    fs::copy(src.parent_path(), folder, fs::copy_options::recursive);
    CoreSettings c;
    c.pluginDirectory = pathToUtf8(fs::canonical(folder.parent_path()));
    auto prefs = root / "home" / "settings.json";
    std::string error;
    {
      Host h(root / "home");
      auto list = pluginCandidates(c, h, {});
      CHECK(list.size() == 1);
      auto p = list[0];
      CHECK(h.pluginIds().empty());
      CHECK(setPluginEnabled(h, c, p, true, error));
      CHECK(h.pluginIds().size() == 1);
      CHECK(!h.views().empty());
      CHECK(c.enabledPlugins.count(p.id));
      c.save(prefs);
    }
    {
      Host h(root / "home");
      auto d = CoreSettings::load(prefs);
      CHECK(restoreEnabledPlugins(h, d).empty());
      CHECK(h.pluginIds().size() == 1);
      auto list = pluginCandidates(d, h, {});
      CHECK(list.size() == 1);
      CHECK(setPluginEnabled(h, d, list[0], false, error));
      CHECK(h.pluginIds().empty());
      CHECK(h.views().empty());
      CHECK(h.commands().empty());
      CHECK(d.enabledPlugins.empty());
      d.save(prefs);
    }
    {
      Host h(root / "home");
      auto d = CoreSettings::load(prefs);
      CHECK(restoreEnabledPlugins(h, d).empty());
      CHECK(h.pluginIds().empty());
      d.enabledPlugins["missing"] = pathToUtf8(root / "missing/plugin.json");
      CHECK(restoreEnabledPlugins(h, d).size() == 1);
      CHECK(d.enabledPlugins.empty());
    }
    fs::remove_all(root);
    return 0;
  } catch (const std::exception &e) {
    std::cerr << e.what() << '\n';
    return 1;
  }
}
