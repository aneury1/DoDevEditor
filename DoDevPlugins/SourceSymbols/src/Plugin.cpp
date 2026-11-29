#include "Common.h"
#include "SourceSymbols.h"
class Symbols final : public Plugin {
  void show(ViewId v, const std::string &path,
            const dodev::symbols::Result &x) {
    TableData t{{"Entity", "Kind", "File:Line"}, {}};
    for (auto &s : x.rows)
      t.rows.push_back({std::to_string(t.rows.size()),
                        {s.name, s.kind, path + ":" + std::to_string(s.line)}});
    ctx_->setValue(v, "symbols", encodeTable(t));
    ctx_->setValue(v, "status", x.parser + " " + x.diagnostics);
  }

public:
  void registerSettings(Context &c) override {
    c.setting("kinds", "Capture kinds (comma-separated)", "string",
              "function,method,class,struct,namespace");
    c.setting("clang", "Clang executable", "string", "");
  }
  void registerCommands(Context &c) override {
    c.command("symbols.scan", "Scan current source", [this](ViewId v) {
      auto path = ctx_->metadata("document.path");
      if (!v)
        v = ctx_->open("symbols.workspace");
      if (path.empty())
        throw std::runtime_error("Open a source file first");
      dodev::symbols::Options o;
      o.captureKinds = ctx_->getSetting("kinds");
      o.clangExecutable = ctx_->getSetting("clang");
      auto text = ctx_->metadata("document.text");
      if (!ctx_->supportsJobs()) {
        show(v, path, dodev::symbols::extract(path, text, o));
        return;
      }
      ctx_->setValue(v, "status", "Parsing source...");
      ctx_->job(
          v,
          [path, text, o](JobToken) {
            return dodev::symbols::extract(path, text, o);
          },
          [this, v, path](std::optional<dodev::symbols::Result> x,
                          bool cancelled, const std::string &e) {
            if (x && !cancelled)
              show(v, path, *x);
            else
              ctx_->setValue(v, "status", cancelled ? "Cancelled" : e);
          });
    });
    c.command("symbols.select", "Select symbol", [](ViewId) {});
  }
  void registerMenus(Context &c) override { c.menu("Tools", "symbols.scan"); }
  void registerWorkspace(Context &c) override {
    c.factory("symbols.workspace", "Source Symbols", ViewLocation::Workspace,
              [this](ViewId v) {
                ctx_->button(v, "scan", "Scan active document", "symbols.scan");
                ctx_->table(v, "symbols", {{"Entity", "Kind", "File:Line"}, {}},
                            "symbols.select");
                ctx_->textViewer(v, "status", "");
              });
  }
};
DODEV_EXPORT_PLUGIN(Symbols)
