#include <dodev/v2/PluginPreferences.h>
#include <dodev/v2/Utf8Path.h>
#include <iostream>
#include <stdexcept>
using namespace dodev::v2;
#define CHECK(x)                                                               \
  do {                                                                         \
    if (!(x))                                                                  \
      throw std::runtime_error(#x);                                            \
  } while (0)
int main(int argc, char **argv) {
  try {
    CHECK(argc == 4);
    auto base = pathFromUtf8(argv[3]);
    fs::remove_all(base);
    fs::create_directories(base / "project");
    Host h(base / "home");
    CoreSettings c;
    c.enabledPlugins["com.dodev.remotejournal"] =
        pathToUtf8(fs::canonical(pathFromUtf8(argv[1])));
    auto errors = restoreEnabledPlugins(h, c);
    CHECK(errors.size() == 1);
    CHECK(errors[0].find("Obsolete Remote Journal binary") !=
          std::string::npos);
    CHECK(c.enabledPlugins.empty());
    CHECK(h.views().empty());
    CHECK(h.workspaceFactories().empty());
    CHECK(h.commands().empty());
    CHECK(h.pluginIds().empty());
    std::string err;
    CHECK(setPluginEnabled(
        h, c,
        {"com.dodev.remotejournal", "Remote Journal", pathFromUtf8(argv[2])},
        true, err));
    CHECK(h.workspaceFactories().size() == 1);
    auto id = h.open("journal.workspace");
    CHECK(id && h.open("journal.workspace", true) == id);
    CHECK(h.views().size() == 1);
    CHECK(h.execute("journal.open"));
    CHECK(h.execute("journal.filters.open"));
    CHECK(h.views().size() == 1);
    h.workspace(base / "project", true);
    CHECK(h.views().size() == 1);
    CHECK(h.workspaceFactories().size() == 1);
    CHECK(h.views().begin()->second.title == "Remote Journal");
    return 0;
  } catch (const std::exception &e) {
    std::cerr << e.what() << '\n';
    return 1;
  }
}
