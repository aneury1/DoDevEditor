#include <algorithm>
#include <chrono>
#include <dodev/v2/Host.h>
#include <dodev/v2/Utf8Path.h>
#include <fstream>
#include <iostream>
#include <stdexcept>
#include <thread>
using namespace dodev::v2;
#define CHECK(x)                                                               \
  do {                                                                         \
    if (!(x))                                                                  \
      throw std::runtime_error(#x);                                            \
  } while (0)
int main(int argc, char **argv) {
  try {
    CHECK(argc == 3);
    auto base = pathFromUtf8(argv[2]);
    fs::remove_all(base);
    fs::create_directories(base / "project");
    std::ofstream(base / "project" / "file.cpp") << "class ProjectTestName {};";
    Host h(base / "home");
    h.workspace(base / "project", false);
    h.document("file.cpp", "int BufferName;", true);
    CHECK(!h.hasCompletionProviders());
    std::string error;
    CHECK(h.load(pathFromUtf8(argv[1]), error));
    CHECK(h.hasCompletionProviders());
    CHECK(h.workspaceFactories().size() == 1);
    auto has = [&](std::string prefix, std::string word, bool manual = false,
                   std::string qualifier = {}) {
      auto result = h.complete(prefix, qualifier, "cpp", manual);
      return std::find(result.begin(), result.end(), word) != result.end();
    };
    CHECK(has("con", "constexpr"));
    CHECK(has("vec", "vector", false, "std"));
    CHECK(has("Buffer", "BufferName"));
    CHECK(!has("c", "class"));
    CHECK(has("c", "class", true));
    h.pollViews();
    for (int i = 0; i < 500 && h.jobCount(); ++i) {
      h.pollJobs();
      std::this_thread::sleep_for(std::chrono::milliseconds(10));
    }
    CHECK(h.jobCount() == 0);
    CHECK(has("Project", "ProjectTestName"));
    CHECK(h.execute("intellisense.report"));
    auto report = h.takeOutputOpenRequest();
    CHECK(report && h.views().at(report).location == DODEV2_OUTPUT);
    CHECK(h.views().at(report).controls.front().value.find("Ready") !=
          std::string::npos);
    CHECK(h.close(report));
    CHECK(h.metadata("document.text") == "int BufferName;");
    std::string snapshot = "int TempName;";
    auto suggestions = h.complete("Temp", "", "cpp", true, &snapshot);
    CHECK(std::find(suggestions.begin(), suggestions.end(), "TempName") !=
          suggestions.end());
    CHECK(h.metadata("document.text") == "int BufferName;");
    CHECK(h.setSetting("com.dodev.intellisense", "automatic", "false"));
    CHECK(!has("con", "constexpr"));
    CHECK(has("con", "constexpr", true));
    CHECK(h.unload("com.dodev.intellisense"));
    CHECK(!h.hasCompletionProviders());
    CHECK(h.complete("con", "", "cpp", true).empty());
    CHECK(h.views().empty());
    std::cout << "Completion host integration passed\n";
    return 0;
  } catch (const std::exception &e) {
    std::cerr << e.what() << '\n';
    return 1;
  }
}
