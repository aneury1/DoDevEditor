#include <chrono>
#include <dodev/sdk/TableData.h>
#include <dodev/v2/Host.h>
#include <iostream>
#include <stdexcept>
#include <thread>
using namespace dodev::v2;
#define CHECK(x)                                                               \
  if (!(x))                                                                    \
  throw std::runtime_error(#x)
int main(int argc, char **argv) {
  try {
    if (argc != 4)
      return 2;
    fs::path base = argv[2];
    fs::create_directories(base / "project");
    Host h(base / "home");
    h.workspace(base / "project", false);
    std::string err;
    CHECK(h.load(argv[1], err));
    CHECK(h.setSetting("com.dodev.httpclient", "fullHistory", "true"));
    Dodev2View req = 0, hist = 0;
    for (auto &x : h.views()) {
      if (x.second.factory == "http.workspace")
        req = x.first;
      if (x.second.factory == "http.history.view")
        hist = x.first;
    }
    CHECK(req && hist);
    CHECK(h.setValue(req, "url", argv[3]));
    CHECK(h.setValue(req, "method", "POST"));
    CHECK(
        h.setValue(req, "headers", "Content-Type: text/plain\nX-Test: sample"));
    CHECK(h.setValue(req, "body", "hello v2"));
    CHECK(h.execute("http.send", req));
    CHECK(h.jobCount() == 1);
    CHECK(h.execute("http.send", req));
    for (int i = 0; i < 500 && h.jobCount(); ++i) {
      h.pollJobs();
      std::this_thread::sleep_for(std::chrono::milliseconds(10));
    }
    CHECK(h.jobCount() == 0);
    size_t count = 0;
    for (auto &x : h.views())
      if (x.second.factory == "http.response") {
        count++;
        auto text = x.second.controls.at(1).value;
        CHECK(text.find("Status: 201") != std::string::npos);
        CHECK(text.find("reply:hello v2") != std::string::npos);
      }
    CHECK(count == 2);
    CHECK(h.execute("http.history", hist));
    for (auto &c : h.views().at(hist).controls)
      if (c.id == "history") {
        auto rows = dodev::sdk::decodeTable(c.value);
        CHECK(rows.rows.size() == 2);
        CHECK(h.selectRow(hist, "history", rows.rows[0].id));
      }
    CHECK(h.setValue(req, "body", "delayed"));
    auto begin = std::chrono::steady_clock::now();
    CHECK(h.execute("http.send", req));
    CHECK(std::chrono::steady_clock::now() - begin < std::chrono::seconds(1));
    CHECK(h.jobCount() == 1);
    CHECK(!h.unload("com.dodev.httpclient"));
    for (int i = 0; i < 500 && h.jobCount(); ++i) {
      h.pollJobs();
      std::this_thread::sleep_for(std::chrono::milliseconds(10));
    }
    CHECK(h.jobCount() == 0);
    bool cancelled = false;
    for (auto &x : h.views())
      if (x.second.factory == "http.response" &&
          x.second.controls.at(1).value == "Request cancelled")
        cancelled = true;
    CHECK(cancelled);
    CHECK(h.unload("com.dodev.httpclient"));
    return 0;
  } catch (const std::exception &e) {
    std::cerr << e.what() << '\n';
    return 1;
  }
}
