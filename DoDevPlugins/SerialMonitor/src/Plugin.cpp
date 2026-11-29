#include "Common.h"
#include "SerialMonitor.h"
#include "dodev/settings/Json.h"
class Serial final : public Plugin {
  std::map<ViewId, std::unique_ptr<dodev::serial::CaptureSession>> sessions;
  void refresh(ViewId v) {
    auto s = sessions.at(v)->snapshot();
    ctx_->setValue(v, "logs", clean(s.status + "\n" + s.output));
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
    j["port"] = ctx_->value(v, "port");
    j["baud"] = ctx_->value(v, "baud");
    std::ofstream f(pathFromUtf8(
        ctx_->storagePath(StorageScope::Workspace, "profile", "json")));
    f << j.dump(2);
    if (!f)
      throw std::runtime_error("Cannot save profile");
  }

public:
  void registerSettings(Context &c) override {
    c.setting("baud", "Default baud", "string", "115200");
    c.setting("administrator", "Capture as administrator (Polkit)", "bool",
              "false");
    c.setting("helper", "Privileged helper executable", "string", "");
  }
  void registerCommands(Context &c) override {
    c.command("serial.profile.save", "Save workspace profile",
              [this](ViewId v) { saveProfile(v); });
    c.command("serial.open", "Serial Monitor",
              [this](ViewId) { ctx_->open("serial.workspace"); });
    c.command("serial.start", "Start capture", [this](ViewId v) {
      dodev::serial::PortOptions o;
      o.port = ctx_->value(v, "port");
      o.baud = std::stoi(ctx_->value(v, "baud"));
      o.captureAsAdministrator = ctx_->getSetting("administrator") == "true";
      o.allowPolkit = o.captureAsAdministrator;
      o.privilegedHelper = ctx_->getSetting("helper");
      auto session = std::make_unique<dodev::serial::CaptureSession>();
      std::string err;
      if (!session->start(o, &err))
        throw std::runtime_error(err);
      auto tab = ctx_->open("serial.capture", OpenMode::NewInstance);
      sessions.emplace(tab, std::move(session));
      ctx_->setValue(tab, "port", o.port);
      refresh(tab);
    });
    c.command("serial.refresh", "Refresh capture",
              [this](ViewId v) { refresh(v); });
    c.command("serial.stop", "Disconnect", [this](ViewId v) {
      sessions.at(v)->stop();
      refresh(v);
    });
    c.command("serial.send", "Send bytes", [this](ViewId v) {
      std::string e;
      if (!sessions.at(v)->sendBytes(ctx_->value(v, "tx"), &e))
        throw std::runtime_error(e);
    });
    c.command("serial.export", "Export text", [this](ViewId v) {
      writeFile(ctx_->value(v, "filename"), sessions.at(v)->exportText());
    });
  }
  void registerMenus(Context &c) override { c.menu("Tools", "serial.open"); }
  void registerWorkspace(Context &c) override {
    c.factory("serial.workspace", "Serial Monitor", ViewLocation::Workspace,
              [this](ViewId v) {
                auto settings = profile();
                ctx_->textField(v, "port", "Port",
                                settings["port"].string("/dev/ttyUSB0"));
                ctx_->textField(
                    v, "baud", "Baud",
                    settings["baud"].string(ctx_->getSetting("baud")));
                ctx_->button(v, "connect", "Start capture", "serial.start");
                ctx_->button(v, "save", "Save workspace profile",
                             "serial.profile.save");
              });
  }
  void registerEditor(Context &c) override {
    c.factory("serial.capture", "Serial Capture", ViewLocation::Editor,
              [this](ViewId v) {
                ctx_->textViewer(v, "port", "");
                ctx_->button(v, "refresh", "Refresh", "serial.refresh");
                ctx_->button(v, "stop", "Disconnect", "serial.stop");
                ctx_->textViewer(v, "logs", "");
                ctx_->textField(v, "tx", "Transmit", "");
                ctx_->button(v, "send", "Send", "serial.send");
                ctx_->textField(v, "filename", "Export filename", "");
                ctx_->button(v, "export", "Export text", "serial.export");
              });
  }
  void registerEvents(Context &c) override {
    c.subscribe("view.closed",
                [this](auto, auto id) { sessions.erase(std::stoull(id)); });
    c.subscribe("workspace.closed", [this](auto, auto) { sessions.clear(); });
  }
  void onUnload() override { sessions.clear(); }
};
DODEV_EXPORT_PLUGIN(Serial)
