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
void wait(Host &h) {
  for (int i = 0; i < 500 && h.jobCount(); ++i) {
    h.pollJobs();
    std::this_thread::sleep_for(std::chrono::milliseconds(10));
  }
  CHECK(h.jobCount() == 0);
}
int main(int argc, char **argv) {
  try {
    if (argc != 4)
      return 2;
    Host h(argv[3]);
    h.workspace(argv[2], false);
    std::string error;
    CHECK(h.load(argv[1], error));
    wait(h);
    Dodev2View id = 0;
    std::string hash;
    for (auto &v : h.views())
      for (auto &c : v.second.controls)
        if (c.id == "commits") {
          id = v.first;
          auto t = dodev::sdk::decodeTable(c.value);
          CHECK(t.rows.size() == 2);
          hash = t.rows[0].id;
        }
    CHECK(id && hash.size() >= 40);
    CHECK(h.selectRow(id, "commits", hash));
    wait(h);
    size_t output = 0;
    for (auto &v : h.views())
      if (v.second.location == DODEV2_OUTPUT) {
        ++output;
        CHECK(v.second.controls.at(0).value.find("second commit") !=
              std::string::npos);
        CHECK(v.second.controls.at(0).value.find("file.txt") !=
              std::string::npos);
      }
    CHECK(output == 1);
    CHECK(h.unload("com.dodev.githistory"));
    CHECK(h.views().empty());
    return 0;
  } catch (const std::exception &e) {
    std::cerr << e.what() << '\n';
    return 1;
  }
}
