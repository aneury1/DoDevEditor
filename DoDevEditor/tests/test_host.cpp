#include <dodev/v2/Host.h>
#include <dodev/v2/Utf8Path.h>
#include <iostream>
#include <stdexcept>
using namespace dodev::v2;
#define CHECK(x)                                                               \
  do {                                                                         \
    if (!(x))                                                                  \
      throw std::runtime_error("Failed: " #x);                                 \
  } while (0)
int main(int argc, char **argv) {
  try {
    CHECK(argc == 3 || argc == 4);
    auto manifest = pathFromUtf8(argv[1]);
    auto root = pathFromUtf8(argv[2]);
    fs::remove_all(root);
    fs::create_directories(root / "project");
    Host h(root / "home");
    for (auto &p : palettes) {
      CHECK(h.selectTheme(p.name));
      for (auto &role : h.roles()) {
        auto pos = role.first.rfind(".foreground");
        if (pos == std::string::npos)
          continue;
        auto bg = h.roles().at(role.first.substr(0, pos) + ".background");
        CHECK(
            dodev::theme::contrast(dodev::theme::parse(role.second, {0, 0, 0}),
                                   dodev::theme::parse(bg, {0, 0, 0})) >= 4.5);
      }
    }
    CHECK(!h.selectTheme("missing"));
    std::string error;
    const std::string owner = "com.simpletran.helloworld";
    CHECK(h.load(manifest, error));
    CHECK(h.pluginIds().size() == 1);
    CHECK(h.commands().size() == 2);
    CHECK(h.menus().size() == 2);
    CHECK(h.shortcuts().size() == 1);
    CHECK(h.settings().size() == 2);
    CHECK(!h.load(manifest, error));
    CHECK(h.pluginIds().size() == 1);
    if (argc == 4) {
      CHECK(!h.load(pathFromUtf8(argv[3]), error));
      CHECK(h.pluginIds().size() == 1);
      CHECK(!h.commands().count("bad.unique"));
      CHECK(h.commands().size() == 2);
    }
    auto workspace = h.views().begin()->first;
    auto factories = h.workspaceFactories();
    CHECK(factories.size() == 1);
    CHECK(!h.close(workspace));
    CHECK(h.views().count(workspace) == 1);
    CHECK(h.pluginIds().size() == 1);
    CHECK(h.open(factories[0].first) == workspace);
    CHECK(h.views().size() == 1);
    CHECK(h.setValue(workspace, "message", "Custom message"));
    CHECK(h.execute("hello.show", workspace));
    CHECK(h.execute("hello.show", workspace));
    size_t editors = 0, outputs = 0;
    Dodev2View editor = 0;
    for (auto &v : h.views()) {
      if (v.second.location == DODEV2_EDITOR) {
        ++editors;
        editor = v.first;
        CHECK(v.second.controls[0].value == "Custom message");
      }
      if (v.second.location == DODEV2_OUTPUT) {
        ++outputs;
        CHECK(v.second.controls[0].value ==
              "Message displayed: Custom message\nMessage displayed: Custom "
              "message\n");
      }
    }
    CHECK(editors == 2 && outputs == 1);
    CHECK(h.execute("hello.log", editor));
    CHECK(h.close(editor));
    CHECK(!h.execute("hello.log", editor));
    Dodev2View output = 0;
    for (auto &v : h.views())
      if (v.second.location == DODEV2_OUTPUT)
        output = v.first;
    CHECK(output && h.close(output));
    CHECK(!h.views().count(output));
    CHECK(!h.close(workspace));
    CHECK(!h.setSetting(owner, "writeLogs", "invalid"));
    CHECK(h.setSetting(owner, "message", "Persisted"));
    CHECK(h.setSetting(owner, "writeLogs", "false"));
    h.workspace(root / "project", false);
    CHECK(h.metadata("workspace.path") ==
          pathToUtf8(fs::canonical(root / "project")));
    CHECK(h.metadata("workspace.storage")
              .find(pathToUtf8(root / "home" / "workspaces")) == 0);
    CHECK(!h.logs().empty() &&
          h.logs().back().find("history.sqlite") != std::string::npos);
    CHECK(h.views().size() == 1);
    CHECK(!h.views().count(workspace));
    CHECK(h.views().begin()->second.location == DODEV2_WORKSPACE);
    CHECK(!h.close(h.views().begin()->first));
    CHECK(h.views().begin()->second.controls[1].value == "Persisted");
    CHECK(h.execute("hello.show"));
    CHECK(h.views().size() == 2);
    h.workspace(root / "project", true);
    CHECK(h.metadata("workspace.storage") ==
          pathToUtf8(fs::canonical(root / "project") / ".dodev"));
    CHECK(fs::is_directory(root / "project" / ".dodev" / "plugins" / owner));
    h.workspace({}, false);
    CHECK(h.views().size() == 1);
    CHECK(h.unload(owner));
    CHECK(h.views().empty() && h.commands().empty() && h.menus().empty() &&
          h.shortcuts().empty() && h.settings().empty());
    CHECK(!h.execute("hello.show"));
    CHECK(h.load(manifest, error));
    CHECK(h.views().begin()->second.controls[1].value == "Persisted");
    CHECK(h.unload(owner));
    std::cout << "V2 loader, six contributions, view isolation, settings "
                 "persistence, workspace reset, unload/reload passed\n";
    return 0;
  } catch (const std::exception &e) {
    std::cerr << e.what() << '\n';
    return 1;
  }
}
