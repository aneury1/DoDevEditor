#include "Engine.h"
#include <algorithm>
#include <chrono>
#include <dodev/sdk/Plugin.h>
#include <sstream>
using namespace dodev::sdk;
class IntelliSense final : public Plugin {
  intel::Index index_;
  ViewId view_ = 0, report_ = 0;
  std::string root_, signature_;
  bool dirty_ = true, force_ = false;
  std::chrono::steady_clock::time_point next_{};
  bool setting(const char *key) { return ctx_->getSetting(key) == "true"; }
  size_t number(const char *key, size_t fallback, size_t low, size_t high) {
    try {
      return std::clamp<size_t>(std::stoul(ctx_->getSetting(key)), low, high);
    } catch (...) {
      return fallback;
    }
  }
  static size_t count(const intel::Catalog &c) {
    size_t n = 0;
    for (auto &x : c)
      n += x.second.size();
    return n;
  }
  void status(const std::string &s) {
    if (view_)
      ctx_->setValue(view_, "status", s);
    if (report_)
      ctx_->setValue(report_, "report", s);
  }
  void indexNow() {
    if (!view_)
      return;
    auto root = ctx_->metadata("workspace.path");
    auto libraries = ctx_->getSetting("libraryPaths");
    bool useWorkspace = setting("workspace"),
         useLibraries = setting("libraries");
    auto signature = libraries +
                     (useWorkspace ? "|workspace" : "|no-workspace") +
                     (useLibraries ? "|libraries" : "|no-libraries");
    if (root != root_ || signature != signature_) {
      ctx_->cancelJobs(view_);
      root_ = root;
      signature_ = signature;
      index_.workspace.clear();
      index_.libraries.clear();
      dirty_ = true;
    }
    if (!dirty_ || ctx_->jobsPending(view_) ||
        std::chrono::steady_clock::now() < next_)
      return;
    dirty_ = false;
    bool force = force_;
    force_ = false;
    auto project =
        useWorkspace && !root.empty()
            ? ctx_->storagePath(StorageScope::Workspace, "symbols", "sqlite")
            : std::string{};
    auto global = ctx_->storagePath(StorageScope::Global, "catalog", "sqlite");
    std::vector<intel::fs::path> paths;
    if (useLibraries) {
      std::istringstream input(libraries);
      std::string path;
      while (std::getline(input, path, ';'))
        if (!path.empty())
          paths.push_back(intel::fs::u8path(path));
    }
    auto v = view_;
    status("Indexing in background...");
    ctx_->job(
        v,
        [root = useWorkspace ? root : std::string{}, project, global, paths,
         force](JobToken token) {
          return intel::build(
              intel::fs::u8path(root), intel::fs::u8path(project),
              intel::fs::u8path(global), paths,
              [&] { return token.cancelled(); }, force);
        },
        [this, v, root, signature](std::optional<intel::Index> result,
                                   bool cancelled, const std::string &error) {
          if (v != view_ || root != root_ || signature != signature_)
            return;
          if (!result || cancelled) {
            status(cancelled ? "Index cancelled" : "Index failed: " + error);
            return;
          }
          index_ = std::move(*result);
          status("Ready | " + std::to_string(index_.files) +
                 " project files | " + std::to_string(count(index_.workspace)) +
                 " project terms | " + std::to_string(index_.libraryFiles) +
                 " library files | " + std::to_string(count(index_.libraries)) +
                 " library terms | " + std::to_string(count(index_.keywords)) +
                 " catalog terms" + (index_.limited ? " | bounded scan" : ""));
          ctx_->log("IntelliSense index updated");
        });
  }
  void queue(bool force = false) {
    dirty_ = true;
    force_ = force_ || force;
    next_ = std::chrono::steady_clock::now() +
            std::chrono::milliseconds(force ? 0 : 500);
  }

public:
  bool onLoad(Context &c) override {
    if (!c.supportsCompletion() || !c.supportsJobs()) {
      c.log("IntelliSense requires Alpha 17 completion/job ABI");
      return false;
    }
    Plugin::onLoad(c);
    index_.keywords = intel::keywords();
    return true;
  }
  void registerSettings(Context &c) override {
    c.setting("automatic", "Automatic code completion", "bool", "true");
    c.setting("keywords", "Language keywords and built-in API names", "bool",
              "true");
    c.setting("document", "Current document identifiers", "bool", "true");
    c.setting("workspace", "Index workspace", "bool", "true");
    c.setting("libraries", "Index configured libraries", "bool", "true");
    c.setting("libraryPaths",
              "Library header/source directories (semicolon separated)",
              "string", "");
    c.setting("minPrefix", "Minimum automatic prefix length", "string", "2");
    c.setting("maxResults", "Maximum suggestions (1-200)", "string", "50");
  }
  void registerCommands(Context &c) override {
    c.command("intellisense.report", "Show IntelliSense index report",
              [this](ViewId) {
                auto v = ctx_->open("intellisense.output");
                ctx_->focusOutput(v);
              });
    c.command("intellisense.reindex", "Rebuild IntelliSense index",
              [this](ViewId) {
                queue(true);
                status("Rebuild queued");
              });
    c.command("intellisense.refresh", "Refresh IntelliSense index",
              [this](ViewId) {
                queue();
                status("Refresh queued");
              });
    c.command("intellisense.saveLibraries", "Apply library paths",
              [this](ViewId v) {
                ctx_->setSetting("libraryPaths", ctx_->value(v, "paths"));
                queue();
              });
    c.command("intellisense.cancel", "Cancel IntelliSense indexing",
              [this](ViewId) {
                dirty_ = false;
                force_ = false;
                ctx_->cancelJobs(view_);
                status("Index cancellation requested");
              });
  }
  void registerMenus(Context &c) override {
    c.menu("Tools", "intellisense.reindex");
    c.menu("Tools", "intellisense.refresh");
    c.menu("Tools", "intellisense.report");
  }
  void registerWorkspace(Context &c) override {
    c.factory(
        "intellisense.workspace", "IntelliSense", ViewLocation::Workspace,
        [this](ViewId v) {
          view_ = v;
          index_.workspace.clear();
          dirty_ = true;
          next_ = {};
          ctx_->statusField(v, "status",
                            "Keyword catalog ready; indexing queued");
          ctx_->textField(v, "paths",
                          "Library directories (semicolon separated)",
                          ctx_->getSetting("libraryPaths"));
          ctx_->button(v, "save", "Apply library paths",
                       "intellisense.saveLibraries");
          ctx_->button(v, "refresh", "Refresh index", "intellisense.refresh");
          ctx_->button(v, "rebuild", "Rebuild index", "intellisense.reindex");
          ctx_->button(v, "cancel", "Cancel indexing", "intellisense.cancel");
          ctx_->button(v, "report", "Show index report", "intellisense.report");
          ctx_->textViewer(
              v, "help",
              "Ctrl+Space: request suggestions\nType two characters for "
              "automatic completion\nEnter/Tab: accept; Esc: dismiss\nOffline "
              "lexical index; semantic LSP not included.");
        });
  }
  void registerOutput(Context &c) override {
    c.factory("intellisense.output", "IntelliSense Index", ViewLocation::Output,
              [this](ViewId v) {
                report_ = v;
                ctx_->textViewer(v, "report",
                                 view_ ? ctx_->value(view_, "status")
                                       : "No active index");
              });
  }
  void registerEvents(Context &c) override {
    c.subscribe("view.closed", [this](auto, auto id) {
      if (id == std::to_string(report_))
        report_ = 0;
      if (id == std::to_string(view_))
        view_ = 0;
    });
    c.subscribe("ui.tick", [this](auto, auto) { indexNow(); });
    c.subscribe("workspace.opened", [this](auto, auto) { queue(); });
    c.subscribe("document.saved", [this](auto, auto) { queue(); });
    c.subscribe("editor.completion_requested", [this](auto, auto prefix) {
      bool manual = ctx_->metadata("completion.trigger") == "manual";
      auto qualifier = ctx_->metadata("completion.qualifier");
      if (!manual && (!setting("automatic") ||
                      (qualifier.empty() &&
                       prefix.size() < number("minPrefix", 2, 1, 16))))
        return;
      intel::Options o{setting("keywords"), setting("document"),
                       setting("workspace"), setting("libraries"),
                       number("maxResults", 50, 1, 200)};
      ctx_->publishCompletions(intel::complete(
          index_, o, ctx_->metadata("completion.language"), prefix, qualifier,
          o.document ? ctx_->metadata("completion.document_text")
                     : std::string{}));
    });
  }
};
DODEV_EXPORT_PLUGIN(IntelliSense)
