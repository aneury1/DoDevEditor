#include <chrono>
#include <dodev/v2/BackgroundResult.h>
#include <dodev/v2/ViewDiff.h>
#include <dodev/v2/WorkspaceSearch.h>
#include <iostream>
#include <stdexcept>
using namespace dodev::v2;
#define CHECK(x)                                                               \
  if (!(x))                                                                    \
  throw std::runtime_error(#x)
int main() {
  try {
    View a{1,
           "plugin",
           "factory",
           "Title",
           DODEV2_WORKSPACE,
           {{DODEV2_TEXT_FIELD, "key", "Text", "one", "", ""}}},
        b = a;
    CHECK(sameView(a, b));
    b.controls[0].value = "two";
    CHECK(!sameView(a, b));
    CHECK(!sameView(a, b, true));
    b = a;
    b.controls[0].selection = "row";
    CHECK(!sameView(a, b));
    a.controls[0].type = DODEV2_TEXT_VIEWER;
    b = a;
    b.controls[0].value = "updated";
    CHECK(!sameView(a, b));
    CHECK(sameView(a, b, true));
    b.controls[0].label = "different";
    CHECK(!sameView(a, b, true));
    auto job = background<int>([](const std::atomic<bool> &cancelled) {
      while (!cancelled)
        std::this_thread::sleep_for(std::chrono::milliseconds(5));
      return 42;
    });
    job->cancelled = true;
    bool ready = false;
    for (int i = 0; i < 100; ++i) {
      {
        std::lock_guard<std::mutex> l(job->mutex);
        if (job->ready) {
          CHECK(job->value && *job->value == 42);
          ready = true;
          break;
        }
      }
      std::this_thread::sleep_for(std::chrono::milliseconds(10));
    }
    CHECK(ready);
    std::atomic<bool> stop{true};
    CHECK(indexWorkspace(std::filesystem::current_path(), 20000, &stop)
              .files.empty());
    CHECK(searchWorkspace(std::filesystem::current_path(),
                          SearchOptions{"test"}, 1000, &stop)
              .hits.empty());
    return 0;
  } catch (const std::exception &e) {
    std::cerr << e.what() << '\n';
    return 1;
  }
}
