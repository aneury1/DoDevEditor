#include <dodev/sdk/Plugin.h>
using namespace dodev::sdk;
class LegacyJournal final : public Plugin {
public:
  void registerWorkspace(Context &c) override {
    c.factory("journal.workspace", "Journal Logs", ViewLocation::Workspace,
              [](ViewId) {});
    c.factory("journal.filters", "Journal Filters", ViewLocation::Workspace,
              [](ViewId) {});
  }
};
DODEV_EXPORT_PLUGIN(LegacyJournal)
