#include <chrono>
#include <dodev/v2/Discovery.h>
#include <dodev/v2/Host.h>
#include <fstream>
#include <iostream>
#include <stdexcept>
#include <thread>
using namespace dodev::v2;
#define CHECK(x)                                                               \
  if (!(x))                                                                    \
  throw std::runtime_error(#x)
int main(int argc, char **argv) {
  try {
    if (argc != 3)
      return 2;
    fs::path base = argv[2];
    fs::create_directories(base / "workspace");
    Host host(base / "home");
    host.workspace(base / "workspace", false);
    auto candidates = discoverPlugins({argv[1]});
    CHECK(candidates.size() == 12);
    for (auto &p : candidates) {
      std::string err;
      if (!host.load(p.manifest, err))
        throw std::runtime_error(p.id + ": " + err);
      std::cout << p.id << " loaded\n";
    }
    CHECK(host.pluginIds().size() == 12);
    auto view = [&](const std::string &factory) {
      for (auto &v : host.views())
        if (v.second.factory == factory)
          return v.first;
      throw std::runtime_error("Missing view: " + factory);
    };
    auto value = [&](Dodev2View v, const std::string &id) {
      for (auto &c : host.views().at(v).controls)
        if (c.id == id)
          return c.value;
      throw std::runtime_error("Missing control: " + id);
    };
    auto qr = view("qr.workspace");
    CHECK(host.setValue(qr, "text", "Hello V2"));
    CHECK(host.execute("qr.generate", qr));
    CHECK(value(view("qr.preview"), "qr").rfind("89504e470d0a1a0a", 0) == 0);
    auto src = base / "workspace" / "readme.md";
    host.document(src.string(), "# Hello V2\n", true);
    CHECK(host.execute("preview.active"));
    CHECK(value(view("preview.editor"), "preview").find("Hello V2") !=
          std::string::npos);
    host.document((base / "workspace" / "main.cpp").string(),
                  "int example(){return 1;}\n", true);
    CHECK(host.execute("symbols.scan", view("symbols.workspace")));
    for (int i = 0; i < 800 && host.jobCount(); ++i) {
      host.pollJobs();
      std::this_thread::sleep_for(std::chrono::milliseconds(10));
    }
    CHECK(host.jobCount() == 0);
    CHECK(value(view("symbols.workspace"), "symbols").find("example") !=
          std::string::npos);
    auto filters = view("journal.filters");
    CHECK(host.execute("journal.apply", filters));
    for (auto &id : host.pluginIds())
      CHECK(host.unload(id));
    CHECK(host.views().empty());
    CHECK(host.commands().empty());
    CHECK(host.menus().empty());
    CHECK(host.settings().empty());
    std::cout
        << "All 12 modules loaded, tested selected actions, and unloaded\n";
    return 0;
  } catch (const std::exception &e) {
    std::cerr << e.what() << '\n';
    return 1;
  }
}
