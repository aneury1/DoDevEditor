#include "Common.h"
#include "JournalExport.h"
#include "JournalRules.h"
#include "dodev/settings/Json.h"
#ifdef _WIN32
#include <windows.h>
#endif
using namespace dodev::journal;
class Journal final : public Plugin {
  struct Capture {
    Session session;
    Table table;
    ViewId output = 0;
    std::string target, lastSessionStatus, status, tableValue;
    unsigned long appliedRevision = ~0UL;
    std::vector<std::string> lastFilter;
  };
  struct Edit {
    size_t index;
    unsigned long revision;
    bool creating;
  };
  std::map<ViewId, std::unique_ptr<Capture>> captures;
  std::map<ViewId, Edit> edits;
  std::shared_ptr<RuleSet> rules = std::make_shared<RuleSet>();
  unsigned long revision = 0;
  ViewId filterView = 0;
  std::filesystem::path loadedPath;
  RuleSpec draftRule;
  static constexpr size_t maxRules = 128;
  std::filesystem::path filterPath() {
    return pathFromUtf8(ctx_->storagePath(
        ctx_->metadata("workspace.path").empty() ? StorageScope::Global
                                                 : StorageScope::Workspace,
        "filters", "json"));
  }
  void loadRules(bool force = false) {
    auto p = filterPath();
    if (p == loadedPath && !force)
      return;
    if (p != loadedPath) {
      rules = std::make_shared<RuleSet>();
      loadedPath.clear();
      ++revision;
    }
    auto next = std::make_shared<RuleSet>();
    if (std::filesystem::exists(p)) {
      std::string error;
      if (!RuleSet::decode(readFile(pathToUtf8(p)), *next, error) ||
          next->rules.size() > maxRules) {
        loadedPath.clear();
        ++revision;
        throw std::runtime_error(error.empty() ? "Too many filter rules"
                                               : error);
      }
    }
    rules = std::move(next);
    loadedPath = p;
    ++revision;
  }
  void saveRules(const RuleSet &value) {
    auto p = filterPath(), tmp = p;
    tmp += ".tmp";
    {
      std::ofstream f(tmp, std::ios::binary | std::ios::trunc);
      f << value.encode();
      f.close();
      if (!f)
        throw std::runtime_error("Cannot write filter JSON");
    }
#ifdef _WIN32
    if (!MoveFileExW(tmp.c_str(), p.c_str(),
                     MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH))
      throw std::runtime_error("Cannot replace filter JSON");
#else
    std::filesystem::rename(tmp, p);
#endif
  }
  TableData ruleTable() {
    TableData t{{"Enabled", "Name", "Type", "Application", "Service", "Payload",
                 "Regex"},
                {}};
    for (size_t i = 0; i < rules->rules.size(); ++i) {
      auto &s = rules->rules[i].spec;
      TableRow r{std::to_string(i),
                 {s.enabled ? "Yes" : "No", s.name, s.type, s.application,
                  s.service, s.payload, s.regex ? "Yes" : "No"}};
      if (s.type == "marker") {
        r.foreground = s.foreground;
        r.background = s.background;
      }
      t.rows.push_back(std::move(r));
    }
    return t;
  }
  void refresh(ViewId v) {
    auto &a = *captures.at(v);
    auto batch = a.session.rowsAfter(a.table.cursor());
    a.lastSessionStatus = batch.status;
    a.table.ingest(batch);
    if (a.appliedRevision != revision) {
      a.table.rules(rules);
      a.appliedRevision = revision;
    }
    TableData t{
        {"Timestamp", "App ID", "Service", "Level", "Payload", "Marker"}, {}};
    auto start =
        a.table.visible().size() > 5000 ? a.table.visible().size() - 5000 : 0;
    for (size_t i = start; i < a.table.visible().size(); i++) {
      auto &x = a.table.at(i);
      auto *m = a.table.marker(i);
      TableRow row{std::to_string(x.id),
                   {x.timestamp, x.applicationId, x.unit, x.level(),
                    clean(x.message), m ? m->name : ""}};
      if (m) {
        row.foreground = m->foreground;
        row.background = m->background;
      }
      t.rows.push_back(std::move(row));
    }
    auto encoded = encodeTable(t);
    if (encoded != a.tableValue) {
      ctx_->setValue(v, "logs", encoded);
      a.tableValue = std::move(encoded);
    }
    auto status = a.target + " | " + batch.status +
                  " | Received: " + std::to_string(batch.received) +
                  " | Dropped: " + std::to_string(batch.dropped) +
                  " | Matching: " + std::to_string(a.table.visible().size());
    if (status != a.status) {
      ctx_->setValue(v, "connection", status);
      a.status = std::move(status);
    }
  }
  std::vector<std::string> filterValues(ViewId v) {
    return {ctx_->value(v, "quickPayload"), ctx_->value(v, "quickMode"),
            ctx_->value(v, "quickApp"), ctx_->value(v, "quickFrom"),
            ctx_->value(v, "quickTo")};
  }
  void quickFilter(ViewId v) {
    auto &a = *captures.at(v);
    a.lastFilter = filterValues(v);
    auto &payload = a.lastFilter[0];
    auto &mode = a.lastFilter[1];
    auto &app = a.lastFilter[2];
    auto &from = a.lastFilter[3];
    auto &to = a.lastFilter[4];
    TableFilter f;
    f.applicationId = app;
    std::string error;
    if (!TimeRange::parse(from, to, f.time, error))
      throw std::runtime_error(error);
    if (payload.size() > 512)
      throw std::runtime_error("Payload pattern exceeds 512 characters");
    if (mode == "Regex" && !payload.empty()) {
      try {
        f.payloadRegex.emplace(payload,
                               std::regex::ECMAScript | std::regex::icase);
      } catch (const std::regex_error &e) {
        throw std::runtime_error(std::string("Invalid regular expression: ") +
                                 e.what());
      }
    } else
      f.payload = payload;
    a.table.filter(std::move(f));
    ctx_->setValue(v, "status", "");
    refresh(v);
  }
  void selectRecord(ViewId v) {
    auto &a = *captures.at(v);
    auto id = ctx_->selectedRow(v, "logs");
    if (id.empty())
      return;
    auto n = std::stoull(id);
    auto &rows = a.table.rows();
    auto i = std::find_if(rows.begin(), rows.end(),
                          [&](const Record &r) { return r.id == n; });
    if (i == rows.end())
      return;
    if (!a.output) {
      a.output = ctx_->open("journal.payload", OpenMode::NewInstance);
      ctx_->linkOutput(v, a.output);
    }
    ctx_->setValue(a.output, "payload", clean(i->message));
    ctx_->focusOutput(a.output);
  }
  void publishRules(RuleSet next) {
    if (loadedPath != filterPath())
      throw std::runtime_error("Reload valid filter JSON before editing");
    if (next.rules.size() > maxRules)
      throw std::runtime_error("Maximum 128 rules");
    saveRules(next);
    rules = std::make_shared<RuleSet>(std::move(next));
    ++revision;
    if (filterView) {
      ctx_->setValue(filterView, "rules", encodeTable(ruleTable()));
      ctx_->setValue(filterView, "enabled", rules->enabled ? "true" : "false");
      ctx_->setValue(filterView, "status",
                     "Saved JSON: " + pathToUtf8(filterPath()));
    }
    for (auto &a : captures)
      refresh(a.first);
  }
  size_t selected(ViewId v) {
    auto s = ctx_->selectedRow(v, "rules");
    if (s.empty())
      throw std::runtime_error("Select a filter first");
    auto i = std::stoull(s);
    if (i >= rules->rules.size())
      throw std::runtime_error("Filter selection is no longer valid");
    return size_t(i);
  }
  void edit(ViewId v, bool create) {
    loadRules();
    auto i = create ? rules->rules.size() : selected(v);
    draftRule = create ? RuleSpec{} : rules->rules.at(i).spec;
    auto tab = ctx_->open("journal.rule", OpenMode::NewInstance);
    edits.emplace(tab, Edit{i, revision, create});
  }
  void commit(ViewId v) {
    auto e = edits.at(v);
    if (e.revision != revision)
      throw std::runtime_error(
          "Filters changed: reopen this rule before editing");
    RuleSpec s;
#define READ(x) s.x = ctx_->value(v, #x);
    READ(name)
    READ(type) READ(payload) READ(application) READ(service) READ(host)
        READ(process) READ(pid) READ(from) READ(to) READ(foreground)
            READ(background)
#undef READ
                s.enabled = ctx_->value(v, "enabled") == "true";
    s.regex = ctx_->value(v, "regex") == "true";
    s.caseSensitive = ctx_->value(v, "caseSensitive") == "true";
    s.minPriority = std::stoi(ctx_->value(v, "minPriority"));
    s.maxPriority = std::stoi(ctx_->value(v, "maxPriority"));
    Rule r;
    std::string error;
    if (!compileRule(s, r, error)) {
      ctx_->setValue(v, "status", error);
      return;
    }
    auto next = *rules;
    if (e.creating)
      next.rules.push_back(std::move(r));
    else
      next.rules.at(e.index) = std::move(r);
    publishRules(std::move(next));
    edits.at(v) = {e.index, revision, false};
    ctx_->setValue(v, "status", "Saved and applied");
  }
  dodev::Json profile() {
    auto j = dodev::Json::object();
    if (ctx_->metadata("workspace.path").empty())
      return j;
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
    for (auto k : {"host", "user", "port", "unit", "auth"})
      j[k] = ctx_->value(v, k);
    std::ofstream f(pathFromUtf8(
        ctx_->storagePath(StorageScope::Workspace, "profile", "json")));
    f << j.dump(2);
    if (!f)
      throw std::runtime_error("Cannot save profile");
  }
  void connect(ViewId v) {
    auto password = ctx_->value(v, "password");
    ctx_->setValue(v, "password", "");
    struct Erase {
      std::string &p;
      ~Erase() {
        volatile char *b = p.empty() ? nullptr : &p[0];
        for (size_t i = 0; i < p.size(); ++i)
          b[i] = 0;
      }
    } erase{password};
    Options o;
    o.host = ctx_->value(v, "host");
    o.user = ctx_->value(v, "user");
    o.unit = ctx_->value(v, "unit");
    o.sshPort = std::stoi(ctx_->value(v, "port"));
    o.lines = std::clamp(std::stoi(ctx_->getSetting("lines")), 1, 10000);
    o.structured = true;
    o.sudoNonInteractive = ctx_->getSetting("sudo") == "true";
    loadRules();
    auto a = std::make_unique<Capture>();
    a->target = o.user + "@" + o.host + ":" + std::to_string(o.sshPort);
    std::string error;
    bool ok = ctx_->value(v, "auth") == "Password"
                  ? a->session.startPassword(o, std::move(password), &error)
                  : a->session.start(o, &error);
    if (!ok) {
      ctx_->setValue(v, "status", error);
      return;
    }
    auto tab = ctx_->open("journal.capture", OpenMode::NewInstance);
    captures.emplace(tab, std::move(a));
    captures.at(tab)->lastFilter = filterValues(tab);
    refresh(tab);
    ctx_->setValue(v, "status",
                   "Connection started; capture updates automatically");
  }
  template <class F> void guarded(ViewId v, F f) {
    try {
      f();
    } catch (const std::exception &e) {
      ctx_->setValue(v, "status", e.what());
    }
  }

public:
  void registerSettings(Context &c) override {
    c.setting("lines", "Initial log count", "string", "200");
    c.setting("sudo", "Noninteractive sudo", "bool", "false");
  }
  void registerCommands(Context &c) override {
    c.command(
        "journal.profile.save", "Save workspace profile", [this](ViewId v) {
          guarded(v, [&] {
            saveProfile(v);
            ctx_->setValue(v, "status", "Profile saved (password excluded)");
          });
        });
    c.command("journal.open", "Remote Journal",
              [this](ViewId) { ctx_->open("journal.workspace"); });
    c.command("journal.start", "Connect SSH",
              [this](ViewId v) { guarded(v, [&] { connect(v); }); });
    c.command("journal.refresh", "Refresh journal",
              [this](ViewId v) { refresh(v); });
    c.command("journal.stop", "Disconnect journal", [this](ViewId v) {
      captures.at(v)->session.stop();
      refresh(v);
    });
    c.command("journal.select", "Select journal record",
              [this](ViewId v) { guarded(v, [&] { selectRecord(v); }); });
    c.command("journal.quick.apply", "Apply quick filters",
              [this](ViewId v) { guarded(v, [&] { quickFilter(v); }); });
    c.command("journal.quick.clear", "Clear quick filters", [this](ViewId v) {
      guarded(v, [&] {
        for (auto key : {"quickPayload", "quickApp", "quickFrom", "quickTo"})
          ctx_->setValue(v, key, "");
        ctx_->setValue(v, "quickMode", "Find");
        quickFilter(v);
      });
    });
    c.command("journal.filters.select", "Select filter", [](ViewId) {});
    c.command("journal.filters.open", "Remote Journal",
              [this](ViewId) { ctx_->open("journal.workspace"); });
    c.command("journal.filters.reload", "Reload filter JSON", [this](ViewId v) {
      guarded(v, [&] {
        loadRules(true);
        ctx_->setValue(v, "rules", encodeTable(ruleTable()));
        ctx_->setValue(v, "enabled", rules->enabled ? "true" : "false");
        ctx_->setValue(v, "status",
                       "Reloaded JSON: " + pathToUtf8(filterPath()));
        for (auto &a : captures)
          refresh(a.first);
      });
    });
    c.command("journal.apply", "Save / apply filter settings",
              [this](ViewId v) {
                guarded(v, [&] {
                  auto next = *rules;
                  next.enabled = ctx_->value(v, "enabled") == "true";
                  publishRules(std::move(next));
                });
              });
    c.command("journal.rule.add", "Add filter",
              [this](ViewId v) { guarded(v, [&] { edit(v, true); }); });
    c.command("journal.rule.edit", "Edit selected filter",
              [this](ViewId v) { guarded(v, [&] { edit(v, false); }); });
    c.command("journal.rule.save", "Save filter",
              [this](ViewId v) { guarded(v, [&] { commit(v); }); });
    c.command("journal.rule.delete", "Delete selected filter",
              [this](ViewId v) {
                guarded(v, [&] {
                  auto i = selected(v);
                  auto next = *rules;
                  next.rules.erase(next.rules.begin() + i);
                  publishRules(std::move(next));
                });
              });
    c.command("journal.rule.duplicate", "Duplicate selected filter",
              [this](ViewId v) {
                guarded(v, [&] {
                  auto i = selected(v);
                  auto next = *rules;
                  auto r = next.rules.at(i);
                  r.spec.name += " copy";
                  next.rules.insert(next.rules.begin() + i + 1, std::move(r));
                  publishRules(std::move(next));
                });
              });
    c.command("journal.rule.toggle", "Enable / disable selected",
              [this](ViewId v) {
                guarded(v, [&] {
                  auto next = *rules;
                  auto &s = next.rules.at(selected(v)).spec;
                  s.enabled = !s.enabled;
                  publishRules(std::move(next));
                });
              });
    for (int direction : {-1, 1})
      c.command(direction < 0 ? "journal.rule.up" : "journal.rule.down",
                direction < 0 ? "Move filter up" : "Move filter down",
                [this, direction](ViewId v) {
                  guarded(v, [&] {
                    auto i = selected(v);
                    if ((direction < 0 && i == 0) ||
                        (direction > 0 && i + 1 == rules->rules.size()))
                      return;
                    auto next = *rules;
                    std::swap(next.rules[i],
                              next.rules[direction < 0 ? i - 1 : i + 1]);
                    publishRules(std::move(next));
                  });
                });
    c.command("journal.export", "Export journal", [this](ViewId v) {
      refresh(v);
      auto &t = captures.at(v)->table;
      auto name = ctx_->value(v, "filename");
      bool visible = ctx_->value(v, "visible") == "true";
      if (pathFromUtf8(name).extension() == ".sqlite" ||
          pathFromUtf8(name).extension() == ".db") {
        std::string e;
        if (!exportSqlite(t, visible, pathFromUtf8(name), e))
          throw std::runtime_error(e);
      } else
        writeFile(name, t.exportText(visible));
    });
  }
  void registerMenus(Context &c) override { c.menu("Tools", "journal.open"); }
  void registerWorkspace(Context &c) override {
    c.factory(
        "journal.workspace", "Remote Journal", ViewLocation::Workspace,
        [this](ViewId v) {
          auto settings = profile();
          ctx_->textField(v, "host", "SSH host",
                          settings["host"].string("localhost"));
          ctx_->textField(v, "user", "SSH user", settings["user"].string(""));
          ctx_->textField(v, "port", "SSH port", settings["port"].string("22"));
          ctx_->textField(v, "unit", "Systemd service",
                          settings["unit"].string(""));
          auto auth = settings["auth"].string();
          ctx_->choice(v, "auth", "Authentication",
                       auth == "Password" ? auth : "SSH key / agent",
                       {"SSH key / agent", "Password"});
          ctx_->control(v, DODEV2_PASSWORD, "password",
                        "SSH password (never saved)", "");
          ctx_->button(v, "connect", "Connect SSH", "journal.start");
          ctx_->button(v, "save", "Save workspace profile",
                       "journal.profile.save");
          ctx_->label(v, "filterHeading", "Saved journal filters");
          std::string status = "Positive: OR; negative: veto; marker: first "
                               "match. JSON storage: " +
                               pathToUtf8(filterPath());
          try {
            loadRules();
          } catch (const std::exception &e) {
            status = e.what();
          }
          filterView = v;
          ctx_->control(v, DODEV2_CHECKBOX, "enabled", "Enable filters",
                        rules->enabled ? "true" : "false");
          ctx_->table(v, "rules", ruleTable(), "journal.filters.select");
          ctx_->button(v, "add", "Add filter", "journal.rule.add");
          ctx_->button(v, "edit", "Edit selected", "journal.rule.edit");
          ctx_->button(v, "delete", "Delete selected", "journal.rule.delete");
          ctx_->button(v, "duplicate", "Duplicate", "journal.rule.duplicate");
          ctx_->button(v, "toggle", "Enable / disable selected",
                       "journal.rule.toggle");
          ctx_->button(v, "up", "Move up", "journal.rule.up");
          ctx_->button(v, "down", "Move down", "journal.rule.down");
          ctx_->button(v, "apply", "Apply enabled state", "journal.apply");
          ctx_->button(v, "reload", "Reload JSON", "journal.filters.reload");
          ctx_->statusField(v, "status",
                            status + " | Verify SSH host key first. Password "
                                     "mode requires POSIX sshpass.");
        });
  }
  void registerEditor(Context &c) override {
    c.factory(
        "journal.rule", "Journal Filter Editor", ViewLocation::Editor,
        [this](ViewId v) {
          auto s = draftRule;
          ctx_->button(v, "save", "Save / apply filter", "journal.rule.save");
          ctx_->textViewer(v, "status", "");
          ctx_->textField(v, "name", "Filter name", s.name);
          ctx_->choice(v, "type", "Filter type", s.type,
                       {"positive", "negative", "marker"});
          ctx_->control(v, DODEV2_CHECKBOX, "enabled", "Enabled",
                        s.enabled ? "true" : "false");
          ctx_->control(v, DODEV2_CHECKBOX, "regex",
                        "Payload regular expression",
                        s.regex ? "true" : "false");
          ctx_->control(v, DODEV2_CHECKBOX, "caseSensitive", "Case sensitive",
                        s.caseSensitive ? "true" : "false");
#define FIELD(x, label) ctx_->textField(v, #x, label, s.x);
          FIELD(payload, "Payload / message")
          FIELD(application, "Application ID") FIELD(service, "Systemd service")
              FIELD(host, "Remote hostname") FIELD(process, "Process")
                  FIELD(pid, "PID") FIELD(from, "From UTC (ISO-8601)")
                      FIELD(to, "To UTC (ISO-8601)")
#undef FIELD
                          std::vector<std::string>
                              priorities = {"-1", "0", "1", "2", "3",
                                            "4",  "5", "6", "7"};
          ctx_->choice(v, "minPriority", "Min priority (-1 = any)",
                       std::to_string(s.minPriority), priorities);
          ctx_->choice(v, "maxPriority", "Max priority (-1 = any)",
                       std::to_string(s.maxPriority), priorities);
          ctx_->label(v, "markerHelp",
                      "Marker colors; 0=Emergency, 7=Debug. All nonempty "
                      "conditions are ANDed.");
          ctx_->control(v, DODEV2_COLOR, "foreground", "Marker text",
                        s.foreground.empty() ? "#FFFFFF" : s.foreground);
          ctx_->control(v, DODEV2_COLOR, "background", "Marker background",
                        s.background.empty() ? "#815000" : s.background);
        });
    c.factory(
        "journal.capture", "Journal Capture", ViewLocation::Editor,
        [this](ViewId v) {
          ctx_->statusField(v, "connection", "Connecting...");
          ctx_->textField(v, "quickPayload", "Payload", "");
          ctx_->choice(v, "quickMode", "Match mode", "Find", {"Find", "Regex"});
          ctx_->textField(v, "quickApp", "App ID / name", "");
          ctx_->textField(v, "quickFrom", "From (UTC)", "");
          ctx_->textField(v, "quickTo", "To (UTC)", "");
          ctx_->button(v, "applyQuick", "Apply filters", "journal.quick.apply");
          ctx_->button(v, "clearQuick", "Clear filters", "journal.quick.clear");
          ctx_->button(v, "refresh", "Refresh", "journal.refresh");
          ctx_->button(v, "stop", "Disconnect", "journal.stop");
          ctx_->statusField(v, "status", "");
          ctx_->table(
              v, "logs",
              {{"Timestamp", "App ID", "Service", "Level", "Payload", "Marker"},
               {}},
              "journal.select");
          ctx_->textField(v, "filename", "Export .txt or .sqlite", "");
          ctx_->control(v, DODEV2_CHECKBOX, "visible",
                        "Export matching records only", "false");
          ctx_->button(v, "export", "Export buffered records",
                       "journal.export");
        });
  }
  void registerOutput(Context &c) override {
    c.factory("journal.payload", "Journal Payload", ViewLocation::Output,
              [this](ViewId v) { ctx_->textViewer(v, "payload", ""); });
  }
  void registerEvents(Context &c) override {
    c.subscribe("view.closed", [this](auto, auto id) {
      auto v = std::stoull(id);
      for (auto &x : captures)
        if (x.second->output == v)
          x.second->output = 0;
      captures.erase(v);
      edits.erase(v);
      if (filterView == v)
        filterView = 0;
    });
    c.subscribe("workspace.closed", [this](auto, auto) {
      captures.clear();
      edits.clear();
      filterView = 0;
      loadedPath.clear();
      rules = std::make_shared<RuleSet>();
      ++revision;
    });
    c.subscribe("ui.tick", [this](auto, auto) {
      for (auto &x : captures) {
        auto &a = *x.second;
        if (filterValues(x.first) != a.lastFilter)
          guarded(x.first, [&] { quickFilter(x.first); });
        auto batch = a.session.rowsAfter(a.table.cursor(), false);
        if (batch.received != a.table.cursor() ||
            a.appliedRevision != revision ||
            a.lastSessionStatus != batch.status)
          refresh(x.first);
      }
    });
  }
  void onUnload() override {
    captures.clear();
    edits.clear();
  }
};
DODEV_EXPORT_PLUGIN(Journal)
