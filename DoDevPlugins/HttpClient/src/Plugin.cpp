#include "Common.h"
#include "HttpClient.h"
class HttpPlugin final : public Plugin {
  using Request = dodev::http::Request;
  std::string report_;
  std::string db() {
    return ctx_->storagePath(ctx_->metadata("workspace.path").empty()
                                 ? StorageScope::Global
                                 : StorageScope::Workspace,
                             "history", "sqlite");
  }
  void show(std::string s) {
    report_ = std::move(s);
    ctx_->open("http.response", OpenMode::NewInstance);
  }
  void history(ViewId v) {
    TableData t{{"Method", "URL", "Status", "Date"}, {}};
    for (auto &x : dodev::http::history(pathFromUtf8(db())))
      t.rows.push_back(
          {std::to_string(x.id), {x.method, x.url, x.status, x.date}});
    ctx_->setValue(v, "history", encodeTable(t));
  }

public:
  void registerSettings(Context &c) override {
    c.setting("timeout", "Timeout seconds", "string", "30");
    c.setting("fullHistory", "Store full request/response (unencrypted)",
              "bool", "false");
    c.setting("historyEnabled", "Save history", "bool", "true");
  }
  void registerCommands(Context &c) override {
    c.command("http.open", "HTTP Client",
              [this](ViewId) { ctx_->open("http.workspace"); });
    c.command("http.cancel", "Cancel HTTP request",
              [this](ViewId v) { ctx_->cancelJobs(v); });
    c.command("http.send", "Send HTTP request", [this](ViewId v) {
      Request q{ctx_->value(v, "method"), ctx_->value(v, "url"),
                ctx_->value(v, "headers"), ctx_->value(v, "body"),
                std::clamp(std::stoi(ctx_->getSetting("timeout")), 1, 120)};
      auto historyEnabled = ctx_->getSetting("historyEnabled") == "true";
      auto full = ctx_->getSetting("fullHistory") == "true";
      auto path = historyEnabled ? db() : std::string{};
      report_ = "Sending HTTP request...";
      auto response = ctx_->open("http.response", OpenMode::NewInstance);
      if (!ctx_->supportsJobs()) {
        auto res = dodev::http::send(q);
        ctx_->setValue(response, "response",
                       clean(dodev::http::report(q, res)));
        if (historyEnabled)
          dodev::http::remember(pathFromUtf8(path), q, res, full, 100);
        return;
      }
      ctx_->job(
          response,
          [q, path, full](JobToken token) {
            auto res = dodev::http::send(q, JobToken::check, &token);
            auto report = clean(dodev::http::report(q, res));
            if (!path.empty() && !token.cancelled())
              try {
                dodev::http::remember(pathFromUtf8(path), q, res, full, 100);
              } catch (const std::exception &e) {
                report += "\nHistory error: " + std::string(e.what());
              }
            return report;
          },
          [this, response](std::optional<std::string> result, bool cancelled,
                           const std::string &error) {
            ctx_->setValue(response, "response",
                           cancelled ? "Request cancelled"
                           : result  ? *result
                                     : error);
          });
    });
    c.command("http.history", "Refresh HTTP history",
              [this](ViewId v) { history(v); });
    c.command("http.select", "Open saved response", [this](ViewId v) {
      auto e = dodev::http::lookup(pathFromUtf8(db()),
                                   std::stoll(ctx_->selectedRow(v, "history")));
      show(e.detail.empty() ? e.method + " " + e.url + "\nStatus: " + e.status
                            : e.detail);
    });
  }
  void registerMenus(Context &c) override { c.menu("Tools", "http.open"); }
  void registerWorkspace(Context &c) override {
    c.factory("http.workspace", "HTTP Client", ViewLocation::Workspace,
              [this](ViewId v) {
                ctx_->textField(v, "method", "Method", "GET");
                ctx_->textField(v, "url", "URL", "http://localhost:8080/");
                ctx_->control(v, DODEV2_TEXT_AREA, "headers", "Headers", "");
                ctx_->control(v, DODEV2_TEXT_AREA, "body", "Body", "");
                ctx_->button(v, "send", "Send", "http.send");
              });
    c.factory("http.history.view", "HTTP History", ViewLocation::Workspace,
              [this](ViewId v) {
                ctx_->button(v, "refresh", "Refresh history", "http.history");
                ctx_->table(v, "history",
                            {{"Method", "URL", "Status", "Date"}, {}},
                            "http.select");
              });
  }
  void registerEditor(Context &c) override {
    c.factory("http.response", "HTTP Request / Response", ViewLocation::Editor,
              [this](ViewId v) {
                ctx_->button(v, "cancel", "Cancel request", "http.cancel");
                ctx_->textViewer(v, "response", report_);
              });
  }
};
DODEV_EXPORT_PLUGIN(HttpPlugin)
