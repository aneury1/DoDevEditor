#include "Archive.h"
#include "QRMatrix.h"
#include <dodev/sdk/Plugin.h>
using namespace dodev::sdk;
class Packager final : public Plugin {
  ViewId workspace_ = 0;
  std::string pendingImage_, pendingText_;
  std::vector<packager::fs::path> selection_;
  std::string root_;
  bool whole_ = true;
  struct Result {
    std::string report, image, text;
  };
  void source(bool whole) {
    auto v = ctx_->open("packager.workspace");
    whole_ = whole;
    root_ = ctx_->metadata("workspace.path");
    selection_ =
        packager::decodeSelection(ctx_->metadata("workspace.selection"));
    ctx_->setValue(v, "source",
                   whole ? "Whole workspace: " + root_
                         : std::to_string(selection_.size()) +
                               " selected item(s)");
    std::string names;
    if (!whole)
      for (auto &p : selection_)
        names += p.u8string() + "\n";
    ctx_->setValue(v, "items", whole ? root_ : names);
  }
  void perform(ViewId v, int mode) {
    if (!v)
      v = workspace_;
    if (!v || ctx_->jobsPending(v))
      return;
    auto root = root_;
    auto paths = selection_;
    auto whole = whole_;
    if (root != ctx_->metadata("workspace.path")) {
      ctx_->setValue(v, "status", "Workspace changed; select source again");
      return;
    }
    auto path = ctx_->value(v, "destination"), url = ctx_->value(v, "url"),
         token = ctx_->value(v, "token");
    auto multipart = ctx_->value(v, "uploadMode") == "Multipart POST";
    ctx_->setValue(v, "token", "");
    if (mode == 0 && path.empty()) {
      ctx_->setValue(v, "status", "Choose a ZIP destination first");
      return;
    }
    if (mode == 1 && url.empty()) {
      ctx_->setValue(v, "status", "Enter an upload URL first");
      return;
    }
    ctx_->setValue(v, "status", "Building ZIP in background...");
    ctx_->job(
        v,
        [root, paths, whole, path, url, token, multipart, mode](JobToken t) {
          auto cancel = [&] { return t.cancelled(); };
          auto zip = packager::archive(packager::fs::u8path(root), paths, whole,
                                       cancel);
          if (cancel())
            throw std::runtime_error("Cancelled");
          Result r;
          auto size = std::to_string(zip.size()) + " ZIP bytes";
          if (mode == 0) {
            auto dest = packager::fs::u8path(path);
            if (dest.extension().empty())
              dest += ".zip";
            packager::save(dest, zip);
            r.report = "Saved " + size + " to " + dest.u8string();
          } else if (mode == 1) {
            r.report = "Uploaded " + size + "\n" +
                       packager::upload(url, zip, token, multipart, cancel);
          } else {
            r.text = packager::qrText(zip);
            auto png = dodevqr::toPng(
                dodevqr::encode(r.text, dodevqr::ErrorCorrection::Medium));
            r.image.assign(png.begin(), png.end());
            r.report = "QR created: " + size;
          }
          return r;
        },
        [this, v](std::optional<Result> r, bool cancelled,
                  const std::string &error) {
          if (v != workspace_)
            return;
          if (!r || cancelled) {
            ctx_->setValue(v, "status",
                           cancelled ? "Operation cancelled"
                                     : "Error: " + error);
            return;
          }
          ctx_->setValue(v, "status",
                         r->report.substr(0, r->report.find('\n')));
          ctx_->setValue(v, "report", r->report);
          if (!r->image.empty()) {
            pendingImage_ = std::move(r->image);
            pendingText_ = std::move(r->text);
            ctx_->open("packager.qr", OpenMode::NewInstance);
          }
        });
  }

public:
  bool onLoad(Context &c) override {
    if (c.metadata("capability.save_path") != "1" || !c.supportsJobs()) {
      c.log("Packager requires Alpha 18 SDK");
      return false;
    }
    return Plugin::onLoad(c);
  }
  void registerSettings(Context &c) override {
    c.setting("uploadUrl", "Default HTTP upload URL", "string", "");
  }
  void registerCommands(Context &c) override {
    c.command("packager.folder", "Package workspace folder",
              [this](ViewId) { source(true); });
    c.command("packager.selected", "Package selected items",
              [this](ViewId) { source(false); });
    c.command("packager.save", "Save ZIP", [this](ViewId v) { perform(v, 0); });
    c.command("packager.upload", "Share ZIP over HTTP",
              [this](ViewId v) { perform(v, 1); });
    c.command("packager.qr", "Share ZIP in QR",
              [this](ViewId v) { perform(v, 2); });
    c.command("packager.cancel", "Cancel packaging",
              [this](ViewId v) { ctx_->cancelJobs(v ? v : workspace_); });
  }
  void registerMenus(Context &c) override {
    c.menu("Tools", "packager.folder");
    c.menu("Tools", "packager.selected");
  }
  void registerWorkspace(Context &c) override {
    c.factory(
        "packager.workspace", "Packager", ViewLocation::Workspace,
        [this](ViewId v) {
          workspace_ = v;
          root_ = ctx_->metadata("workspace.path");
          whole_ = true;
          selection_.clear();
          ctx_->statusField(v, "source", "Whole workspace: " + root_);
          ctx_->button(v, "whole", "Use whole workspace", "packager.folder");
          ctx_->button(v, "selected", "Use current file selection",
                       "packager.selected");
          ctx_->textViewer(v, "items", root_);
          ctx_->savePath(v, "destination", "ZIP destination", "",
                         "ZIP archive (*.zip)|*.zip");
          ctx_->button(v, "save", "Save ZIP", "packager.save");
          ctx_->textField(v, "url", "HTTP / HTTPS upload endpoint",
                          ctx_->getSetting("uploadUrl"));
          ctx_->choice(v, "uploadMode", "Upload format", "Multipart POST",
                       {"Multipart POST", "Raw ZIP POST"});
          ctx_->control(v, DODEV2_PASSWORD, "token",
                        "Optional bearer token (HTTPS only)", "");
          ctx_->button(v, "upload", "Upload ZIP to endpoint",
                       "packager.upload");
          ctx_->button(v, "qr", "Generate binary ZIP QR", "packager.qr");
          ctx_->button(v, "cancel", "Cancel operation", "packager.cancel");
          ctx_->statusField(v, "status",
                            "Ready; sharing includes on-disk files only");
          ctx_->textViewer(
              v, "report",
              "ZIP includes hidden files and subfolders. Review selection "
              "before sharing. Single QR limit: 1700 ZIP bytes.");
        });
  }
  void registerEditor(Context &c) override {
    c.factory("packager.qr", "Package QR", ViewLocation::Editor,
              [this](ViewId v) {
                ctx_->label(v, "hint",
                            "Scan and decode DODEVZIP1 Base64 to restore ZIP. "
                            "Not encrypted.");
                ctx_->image(v, "qr", pendingImage_);
                ctx_->textViewer(v, "encoded", pendingText_);
              });
  }
  void registerEvents(Context &c) override {
    c.subscribe("view.closed", [this](auto, auto id) {
      if (id == std::to_string(workspace_))
        workspace_ = 0;
    });
  }
};
DODEV_EXPORT_PLUGIN(Packager)
