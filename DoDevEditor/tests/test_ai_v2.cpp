#include <chrono>
#include <dodev/sdk/TableData.h>
#include <dodev/v2/Host.h>
#include <fstream>
#include <iostream>
#include <thread>
using namespace dodev::v2;
#define CHECK(x)                                                               \
  if (!(x))                                                                    \
  throw std::runtime_error(#x)
static std::string read(const fs::path &path) {
  std::ifstream in(path, std::ios::binary);
  return std::string((std::istreambuf_iterator<char>(in)), {});
}
int main(int argc, char **argv) {
  try {
    if (argc != 4)
      return 2;
    fs::path base = argv[2];
    fs::create_directories(base);
    Host h(base / "home");
    std::string err;
    CHECK(h.load(argv[1], err));
    const std::string id = "com.dodev.aiassistant";
    auto v = h.open("ai.workspace");
    CHECK(v);
    auto val = [&](Dodev2View view, const std::string &k) {
      for (auto &c : h.views().at(view).controls)
        if (c.id == k)
          return c.value;
      throw std::runtime_error("Missing control " + k);
    };
    auto until = [&](auto predicate) {
      for (int i = 0; i < 600; ++i) {
        h.pollJobs();
        if (predicate())
          return true;
        std::this_thread::sleep_for(std::chrono::milliseconds(10));
      }
      return false;
    };
    auto wait = [&]() { CHECK(until([&] { return h.jobCount() == 0; })); };
    auto seen = [&](const std::string &name) {
      CHECK(until([&] { return fs::exists(base / (name + ".received")); }));
    };
    auto release = [&](const std::string &name) {
      std::ofstream(base / (name + ".release")) << "ready";
    };
    auto checkBody = [&](Dodev2View o, const std::string &name) {
      seen(name);
      CHECK(val(o, "payload") == read(base / (name + ".body")));
    };
    CHECK(h.setSetting(id, "llamaEndpoint",
                       std::string(argv[3]) + "/llama/v1/chat/completions"));
    CHECK(h.setSetting(id, "systemPrompt", "You are a helpful assistant."));
    CHECK(h.execute("ai.apply", v));
    CHECK(val(v, "model").empty());
    CHECK(h.setValue(v, "question", "hello"));
    CHECK(h.execute("ai.send", v));
    auto o = h.takeOutputOpenRequest();
    CHECK(o && h.views().at(o).location == DODEV2_OUTPUT);
    CHECK(h.views().at(o).factory == "ai.diagnostics");
    CHECK(val(o, "payload").find("hello") != std::string::npos);
    CHECK(val(o, "progress").find("Queued") != std::string::npos);
    checkBody(o, "hello");
    CHECK(h.jobCount() == 1);
    CHECK(until([&] {
      return val(o, "progress")
                 .find("Request uploaded; waiting for response") !=
             std::string::npos;
    }));
    auto first = val(o, "progress");
    CHECK(until([&] { return val(o, "progress") != first; }));
    CHECK(h.jobCount() == 1);
    // Closing a diagnostic view does not cancel the underlying request or
    // recreate it on a timer.
    CHECK(h.close(o));
    for (int i = 0; i < 60; ++i) {
      h.pollJobs();
      std::this_thread::sleep_for(std::chrono::milliseconds(10));
    }
    CHECK(h.views().count(o) == 0);
    CHECK(h.jobCount() == 1);
    CHECK(h.execute("ai.diagnostics", v));
    o = h.takeOutputOpenRequest();
    CHECK(o);
    checkBody(o, "hello");
    release("hello");
    wait();
    CHECK(val(o, "progress").find("Status: Completed") != std::string::npos);
    CHECK(val(o, "progress").find("HTTP status: 200") != std::string::npos);
    CHECK(val(h.open("ai.chat"), "chat").find("local reply") !=
          std::string::npos);
    CHECK(h.execute("ai.models", v));
    wait();
    auto models = dodev::sdk::decodeTable(val(v, "models"));
    CHECK(models.rows.size() == 1);
    CHECK(h.selectRow(v, "models", models.rows[0].id));
    CHECK(val(v, "model") == "fixture-model");
    CHECK(h.setValue(v, "provider", "Custom / OpenAI-compatible"));
    CHECK(h.execute("ai.send", v));
    CHECK(h.jobCount() == 0);
    CHECK(h.setSetting(id, "customEndpoint",
                       std::string(argv[3]) + "/custom/v1/chat/completions"));
    CHECK(h.setSetting(id, "customModel", "custom-model"));
    CHECK(h.setSetting(id, "customAuthMode", "bearer"));
    CHECK(h.setSetting(id, "customTokenField", "max_completion_tokens"));
    CHECK(h.execute("ai.apply", v));
    CHECK(val(o, "payload").empty());
    CHECK(h.setValue(v, "sessionKey", "fixture-secret"));
    CHECK(h.setValue(v, "question", "second"));
    CHECK(h.execute("ai.send", v));
    CHECK(h.takeOutputOpenRequest() == o);
    wait();
    checkBody(o, "second");
    CHECK(val(o, "payload").find("fixture-secret") == std::string::npos);
    CHECK(val(o, "progress").find("fixture-secret") == std::string::npos);
    CHECK(val(h.open("ai.chat"), "chat").find("remote reply") !=
          std::string::npos);
    CHECK(val(h.open("ai.chat"), "chat").find("local reply") ==
          std::string::npos);
    CHECK(h.setValue(v, "question", "fail"));
    CHECK(h.execute("ai.send", v));
    wait();
    checkBody(o, "fail");
    CHECK(val(o, "progress").find("Status: Failed: HTTP 429") !=
          std::string::npos);
    CHECK(val(o, "progress").find("HTTP status: 429") != std::string::npos);
    CHECK(val(o, "progress").find("fixture-secret") == std::string::npos);
    CHECK(val(o, "payload").find("remote reply") !=
          std::string::npos); // actual bounded conversation history
    CHECK(h.setValue(v, "question", "cancel"));
    CHECK(h.execute("ai.send", v));
    checkBody(o, "cancel");
    CHECK(h.execute("ai.cancel", v));
    CHECK(val(o, "progress").find("Cancellation requested") !=
          std::string::npos);
    wait();
    release("cancel");
    CHECK(val(o, "progress").find("Status: Cancelled") != std::string::npos);
    CHECK(h.execute("ai.clearDiagnostics", o));
    CHECK(val(o, "payload").empty());
    for (auto &f : fs::recursive_directory_iterator(base / "home"))
      if (f.is_regular_file()) {
        auto contents = read(f.path());
        CHECK(contents.find("fixture-secret") == std::string::npos);
        CHECK(contents.find("remote reply") == std::string::npos);
      }
    CHECK(h.setValue(v, "provider", "OpenAI"));
    CHECK(h.execute("ai.apply", v));
    CHECK(val(v, "endpoint") == "https://api.openai.com/v1/chat/completions");
    CHECK(val(v, "sessionKey").empty());
    CHECK(h.unload(id));
    return 0;
  } catch (const std::exception &e) {
    std::cerr << e.what() << '\n';
    return 1;
  }
}
