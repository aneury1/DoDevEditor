#include <dodev/sdk/Plugin.h>
using namespace dodev::sdk;
class Bad : public Plugin {
 public:
  void registerCommands(Context& c) override {
    c.command("bad.unique", "Temporary", [](ViewId) {});
    c.command("hello.show", "Collision", [](ViewId) {});
  }
};
DODEV_EXPORT_PLUGIN(Bad)
