#include "Common.h"
#include "QRMatrix.h"
#include "QRPayload.h"
class QR final : public Plugin {
  std::string image;

public:
  void registerSettings(Context &c) override {
    c.setting("encrypt", "Encrypt binary payload (password required)", "bool",
              "false");
  }
  void registerCommands(Context &c) override {
    c.command("qr.open", "QR Code",
              [this](ViewId) { ctx_->open("qr.workspace"); });
    c.command("qr.generate", "Generate QR", [this](ViewId v) {
      auto text = ctx_->value(v, "text"), path = ctx_->value(v, "path"),
           pw = ctx_->value(v, "password");
      bool enc = ctx_->getSetting("encrypt") == "true";
      if (!path.empty() || enc)
        text = dodevqr::wrapPayload(
            path.empty() ? text : dodevqr::packPath(pathFromUtf8(path)), enc,
            pw);
      auto qr = dodevqr::encode(text);
      auto bytes = dodevqr::toPng(qr);
      auto name = ctx_->value(v, "export");
      if (!name.empty())
        writeFile(name, std::string(bytes.begin(), bytes.end()));
      image.assign(bytes.begin(), bytes.end());
      ctx_->setValue(v, "password", "");
      ctx_->open("qr.preview", OpenMode::NewInstance);
    });
  }
  void registerMenus(Context &c) override { c.menu("Tools", "qr.open"); }
  void registerWorkspace(Context &c) override {
    c.factory("qr.workspace", "QR Code", ViewLocation::Workspace,
              [this](ViewId v) {
                ctx_->control(v, DODEV2_TEXT_AREA, "text", "Text", "");
                ctx_->textField(v, "path", "Optional file or folder", "");
                ctx_->control(v, DODEV2_PASSWORD, "password",
                              "Encryption password", "");
                ctx_->textField(v, "export", "Optional new PNG filename", "");
                ctx_->button(v, "generate", "Generate", "qr.generate");
              });
  }
  void registerEditor(Context &c) override {
    c.factory(
        "qr.preview", "QR Preview", ViewLocation::Editor, [this](ViewId v) {
          ctx_->image(v, "qr", image);
          ctx_->label(v, "saveHint",
                      "Save the generated image using Save PNG As... above.");
        });
  }
};
DODEV_EXPORT_PLUGIN(QR)
