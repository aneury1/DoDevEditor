#include <dodev/v2/CoreSettings.h>
#include <iostream>
#include <stdexcept>
int main(int argc, char **argv) {
  try {
    if (argc != 2)
      return 2;
    auto p = std::filesystem::path(argv[1]);
    std::filesystem::remove(p);
    auto c = dodev::v2::CoreSettings::load(p);
    if (c.fontSize != 11)
      return 1;
    c.theme = "Nord Night";
    c.fontSize = 18;
    c.tabWidth = 8;
    c.useTabs = true;
    c.wrap = true;
    c.syntaxColors["comment"] = "#123456";
    c.pluginDirectory = "/custom plugins";
    c.enabledPlugins["com.test.plugin"] = "/custom plugins/plugin.json";
    c.defaultTerminalProfile = "Custom shell";
    c.customTerminalProfiles.push_back(
        {"Custom shell", {"/path with spaces/shell", "--flag", "two words"}});
    c.save(p);
    auto d = dodev::v2::CoreSettings::load(p);
    if (d.defaultTerminalProfile != c.defaultTerminalProfile ||
        d.customTerminalProfiles.size() != 1 ||
        d.customTerminalProfiles[0].argv != c.customTerminalProfiles[0].argv ||
        d.theme != c.theme || d.fontSize != 18 || d.tabWidth != 8 ||
        !d.useTabs || !d.wrap || d.syntaxColors != c.syntaxColors ||
        d.pluginDirectory != c.pluginDirectory ||
        d.enabledPlugins != c.enabledPlugins)
      return 1;
    c.fontSize = 90;
    c.save(p);
    if (dodev::v2::CoreSettings::load(p).fontSize != 48)
      return 1;
    std::filesystem::remove(p);
    return 0;
  } catch (const std::exception &e) {
    std::cerr << e.what();
    return 1;
  }
}
