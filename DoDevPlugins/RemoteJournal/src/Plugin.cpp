#include "Common.h"
#include "JournalExport.h"
#include "JournalRules.h"
#include "dodev/settings/Json.h"
class Journal final : public Plugin {
  struct Capture {
    dodev::journal::Session session;
    dodev::journal::Table table;
  };
  std::map<ViewId, std::unique_ptr<Capture>> captures;
  std::shared_ptr<dodev::journal::RuleSet> rules =
      std::make_shared<dodev::journal::RuleSet>();
  void refresh(ViewId v) {
    auto& a = *captures.at(v);
    a.table.ingest(a.session.rowsAfter(a.table.cursor()));
    a.table.rules(rules);
    TableData t{
        {"Timestamp", "App ID", "Service", "Level", "Payload", "Marker"}, {}};
    auto start =
        a.table.visible().size() > 5000 ? a.table.visible().size() - 5000 : 0;
    for (size_t i = start; i < a.table.visible().size(); i++) {
      auto& x = a.table.at(i);
      auto* m = a.table.marker(i);
      t.rows.push_back({std::to_string(x.id),
                        {x.timestamp, x.applicationId, x.unit, x.level(),
                         clean(x.message), m ? m->name : ""}});
    }
    ctx_->setValue(v, "logs", encodeTable(t));
  }
  dodev::Json profile() {
    auto j = dodev::Json::object();
    if (ctx_->metadata("workspace.path").empty()) return j;
    auto path = pathFromUtf8(
        ctx_->storagePath(StorageScope::Workspace, "profile", "json"));
    std::ifstream f(path);
    if (f) {
      std::ostringstream o;
      o << f.rdbuf();
      if (!dodev::Json::parse(o.str(), j) || !j.isObject())
        throw std::runtime_error("Invalid workspace profile JSON");
    }
    return j;
  }
  void saveProfile(ViewId v) {
    if (ctx_->metadata("workspace.path").empty())
      throw std::runtime_error("Open a workspace before saving profiles");
    dodev::Json j = dodev::Json::object();
    j["host"] = ctx_->value(v, "host");
    j["user"] = ctx_->value(v, "user");
    j["port"] = ctx_->value(v, "port");
    j["unit"] = ctx_->value(v, "unit");
    std::ofstream f(pathFromUtf8(
        ctx_->storagePath(StorageScope::Workspace, "profile", "json")));
    f << j.dump(2);
    if (!f) throw std::runtime_error("Cannot save profile");
  }

 public:
  void registerSettings(Context& c) override {
    c.setting("lines", "Initial log count", "string", "200");
    c.setting("sudo", "Noninteractive sudo", "bool", "false");
  }
  void registerCommands(Context& c) override {
    c.command("journal.profile.save", "Save workspace profile",
              [this](ViewId v) { saveProfile(v); });
    c.command("journal.open", "Journal Logs",
              [this](ViewId) { ctx_->open("journal.workspace"); });
    c.command("journal.start", "Connect SSH", [this](ViewId v) {
      dodev::journal::Options o;
      o.host = ctx_->value(v, "host");
      o.user = ctx_->value(v, "user");
      o.unit = ctx_->value(v, "unit");
      o.sshPort = std::stoi(ctx_->value(v, "port"));
      o.lines = std::clamp(std::stoi(ctx_->getSetting("lines")), 1, 20000);
      o.structured = true;
      o.sudoNonInteractive = ctx_->getSetting("sudo") == "true";
      auto a = std::make_unique<Capture>();
      std::string error;
      if (!a->session.start(o, &error)) throw std::runtime_error(error);
      auto tab = ctx_->open("journal.capture", OpenMode::NewInstance);
      captures.emplace(tab, std::move(a));
      refresh(tab);
    });
    c.command("journal.refresh", "Refresh journal",
              [this](ViewId v) { refresh(v); });
    c.command("journal.stop", "Disconnect journal", [this](ViewId v) {
      captures.at(v)->session.stop();
      refresh(v);
    });
    c.command("journal.select", "Select journal record", [this](ViewId) {});
    c.command("journal.apply", "Apply filter JSON", [this](ViewId v) {
      auto next = std::make_shared<dodev::journal::RuleSet>();
      std::string e;
      if (!dodev::journal::RuleSet::decode(ctx_->value(v, "rules"), *next, e))
        throw std::runtime_error(e);
      rules = next;
      for (auto& a : captures) refresh(a.first);
      ctx_->setValue(v, "status", "Filters applied to all captures");
    });
    c.command("journal.export", "Export journal", [this](ViewId v) {
      refresh(v);
      auto& t = captures.at(v)->table;
      auto name = ctx_->value(v, "filename");
      if (pathFromUtf8(name).extension() == ".sqlite" ||
          pathFromUtf8(name).extension() == ".db") {
        std::string e;
        if (!dodev::journal::exportSqlite(t, false, pathFromUtf8(name), e))
          throw std::runtime_error(e);
      } else
        writeFile(name, t.exportText(false));
    });
  }
  void registerMenus(Context& c) override { c.menu("Tools", "journal.open"); }
  void registerWorkspace(Context& c) override {
    c.factory(
        "journal.workspace", "Journal Logs", ViewLocation::Workspace,
        [this](ViewId v) {
          auto settings = profile();
          ctx_->textField(v, "host", "SSH host",
                          settings["host"].string("localhost"));
          ctx_->textField(v, "user", "SSH user", settings["user"].string(""));
          ctx_->textField(v, "port", "SSH port", settings["port"].string("22"));
          ctx_->textField(v, "unit", "Systemd service",
                          settings["unit"].string(""));
          ctx_->button(v, "connect", "Connect (SSH key/agent)",
                       "journal.start");
          ctx_->button(v, "save", "Save workspace profile",
                       "journal.profile.save");
        });
    c.factory("journal.filters", "Journal Filters", ViewLocation::Workspace,
              [this](ViewId v) {
                ctx_->control(v, DODEV2_TEXT_AREA, "rules",
                              "DLT-style rules JSON", rules->encode());
                ctx_->button(v, "apply", "Apply filters", "journal.apply");
                ctx_->textViewer(v, "status", "");
              });
  }
  void registerEditor(Context& c) override {
    c.factory(
        "journal.capture", "Journal Capture", ViewLocation::Editor,
        [this](ViewId v) {
          ctx_->button(v, "refresh", "Refresh", "journal.refresh");
          ctx_->button(v, "stop", "Disconnect", "journal.stop");
          ctx_->table(
              v, "logs",
              {{"Timestamp", "App ID", "Service", "Level", "Payload", "Marker"},
               {}},
              "journal.select");
          ctx_->textField(v, "filename", "Export .txt or .sqlite", "");
          ctx_->button(v, "export", "Export all buffered", "journal.export");
        });
  }
  void registerEvents(Context& c) override {
    c.subscribe("view.closed",
                [this](auto, auto id) { captures.erase(std::stoull(id)); });
    c.subscribe("workspace.closed", [this](auto, auto) { captures.clear(); });
  }
  void onUnload() override { captures.clear(); }
};
DODEV_EXPORT_PLUGIN(Journal)
