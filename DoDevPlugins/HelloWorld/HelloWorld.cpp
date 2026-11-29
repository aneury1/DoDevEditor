#include <dodev/sdk/Plugin.h>
using namespace dodev::sdk;
// The only dependency on the editor is the installed SDK.
class HelloWorld final : public Plugin {
  void output(const std::string &msg) {
    if (ctx_->getSetting("writeLogs") != "true")
      return;
    auto v = ctx_->open("hello.output");
    ctx_->appendLine(v, "logs", msg);
  }

public:
  void registerCommands(Context &c) override {
    c.command("hello.show", "Show Hello World", [this](ViewId source) {
      // Read the Workspace field, or use the global setting from a menu.
      auto text =
          source ? ctx_->value(source, "message") : ctx_->getSetting("message");
      auto v = ctx_->open("hello.editor", OpenMode::NewInstance);
      ctx_->setValue(v, "message", text);
      output("Message displayed: " + text);
    });
    c.command("hello.log", "Write to Output", [this](ViewId source) {
      output("From Editor: " + ctx_->value(source, "message"));
    });
  }
  void registerMenus(Context &c) override {
    c.menu("Tools", "hello.show");
    c.menu("Editor.Context", "hello.show");
  }
  void registerSettings(Context &c) override {
    c.setting("message", "Default message", "string", "Hello DoDevEditor!");
    c.setting("writeLogs", "Write to Output", "bool", "true");
  }
  void registerWorkspace(Context &c) override {
    c.factory("hello.workspace", "Hello World", ViewLocation::Workspace,
              [this](ViewId v) {
                ctx_->label(v, "heading", "Hello World Plugin");
                ctx_->textField(v, "message", "Message",
                                ctx_->getSetting("message"));
                ctx_->button(v, "send", "Show message", "hello.show");
              });
  }
  void registerEditor(Context &c) override {
    c.factory("hello.editor", "Hello World", ViewLocation::Editor,
              [this](ViewId v) {
                ctx_->textViewer(v, "message", ctx_->getSetting("message"));
                ctx_->button(v, "log", "Write to Output", "hello.log");
              });
  }
  void registerOutput(Context &c) override {
    c.factory("hello.output", "Hello World Logs", ViewLocation::Output,
              [this](ViewId v) { ctx_->textViewer(v, "logs", ""); });
  }
  void registerKeybindings(Context &c) override {
    c.shortcut("Ctrl+Alt+H", "hello.show");
  }
  void registerEvents(Context &c) override {
    c.subscribe("workspace.opened", [this](std::string, std::string path) {
      output("Workspace opened: " + path);
      // Resolve storage through the common API, not via a hard-coded path.
      auto file =
          ctx_->storagePath(StorageScope::Workspace, "history", "sqlite");
      ctx_->log("Workspace history location: " + file);
    });
  }
};
DODEV_EXPORT_PLUGIN(HelloWorld)
