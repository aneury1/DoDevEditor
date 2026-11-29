#include "GitHistory.h"
#include <dodev/sdk/Plugin.h>
#include <dodev/v2/Utf8Path.h>
using namespace dodev::sdk;
class GitPlugin final : public Plugin {
  static TableData history(const std::string &path, const std::string &exe,
                           const std::function<bool()> &cancelled = {}) {
    TableData t{{"Message", "Hash", "Committer", "Date"}, {}};
    if (path.empty())
      return t;
    auto rows =
        dodev::git::history(dodev::v2::pathFromUtf8(path), 100, exe, cancelled);
    for (auto &r : rows)
      t.rows.push_back({r.hash, {r.message, r.hash, r.committer, r.date}});
    return t;
  }
  void refresh(ViewId v) {
    auto path = ctx_->metadata("workspace.path"),
         exe = ctx_->getSetting("gitExecutable");
    if (path.empty())
      return;
    try {
      if (!ctx_->supportsJobs()) {
        ctx_->setValue(v, "commits", encodeTable(history(path, exe)));
        ctx_->setValue(v, "status",
                       "Select a commit to inspect details in Output.");
        return;
      }
      ctx_->setValue(v, "status", "Loading Git history...");
      ctx_->job(
          v,
          [path, exe](JobToken t) {
            return history(path, exe, [t] { return t.cancelled(); });
          },
          [this, v](std::optional<TableData> rows, bool cancelled,
                    const std::string &e) {
            if (rows && !cancelled) {
              ctx_->setValue(v, "commits", encodeTable(*rows));
              ctx_->setValue(v, "status",
                             "Select a commit to inspect details in Output.");
            } else
              ctx_->setValue(v, "status", cancelled ? "Cancelled" : e);
          });
    } catch (const std::exception &e) {
      ctx_->setValue(v, "status", e.what());
    }
  }

public:
  void registerCommands(Context &c) override {
    c.command("git.refresh", "Refresh Git History", [this](ViewId v) {
      if (!v)
        v = ctx_->open("git.workspace");
      refresh(v);
    });
    c.command("git.select", "Show commit details", [this](ViewId v) {
      auto id = ctx_->selectedRow(v, "commits");
      auto o = ctx_->open("git.output");
      auto path = ctx_->metadata("workspace.path"),
           exe = ctx_->getSetting("gitExecutable");
      auto patch = ctx_->getSetting("showPatch") == "true";
      try {
        if (!ctx_->supportsJobs()) {
          ctx_->setValue(o, "details",
                         dodev::git::details(dodev::v2::pathFromUtf8(path), id,
                                             patch, exe));
          return;
        }
        ctx_->setValue(o, "details", "Loading commit details...");
        ctx_->job(
            o,
            [path, id, patch, exe](JobToken t) {
              return dodev::git::details(dodev::v2::pathFromUtf8(path), id,
                                         patch, exe,
                                         [t] { return t.cancelled(); });
            },
            [this, o](std::optional<std::string> result, bool cancelled,
                      const std::string &e) {
              ctx_->setValue(o, "details",
                             cancelled ? "Cancelled"
                             : result  ? *result
                                       : e);
            });
      } catch (const std::exception &e) {
        ctx_->setValue(o, "details", e.what());
      }
    });
  }
  void registerMenus(Context &c) override { c.menu("Tools", "git.refresh"); }
  void registerSettings(Context &c) override {
    c.setting("gitExecutable", "Git executable", "string", "git");
    c.setting("showPatch", "Include patch", "bool", "true");
  }
  void registerWorkspace(Context &c) override {
    c.factory("git.workspace", "Git", ViewLocation::Workspace,
              [this](ViewId v) {
                ctx_->button(v, "refresh", "Refresh history", "git.refresh");
                ctx_->table(v, "commits",
                            {{"Message", "Hash", "Committer", "Date"}, {}},
                            "git.select");
                ctx_->textViewer(v, "status", "");
                refresh(v);
              });
  }
  void registerOutput(Context &c) override {
    c.factory("git.output", "Git commit details", ViewLocation::Output,
              [this](ViewId v) { ctx_->textViewer(v, "details", ""); });
  }
};
DODEV_EXPORT_PLUGIN(GitPlugin)
