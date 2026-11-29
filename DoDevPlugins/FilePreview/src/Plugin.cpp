#include "Common.h"
#include "FilePreview.h"
class Preview final : public Plugin {
  std::string html, image;
  void open(std::string path, std::string text, bool fromDisk) {
    image.clear();
    auto ext = pathFromUtf8(path).extension().string();
    std::transform(ext.begin(), ext.end(), ext.begin(),
                   [](unsigned char c) { return std::tolower(c); });
    if (ext == ".png" || ext == ".jpg" || ext == ".jpeg" || ext == ".bmp" ||
        ext == ".gif" || ext == ".ico" || ext == ".tiff") {
      image = preview::readBounded(pathFromUtf8(path), 8 * 1024 * 1024);
    } else if (ext == ".pdf" || ext == ".svg" || ext == ".puml" ||
               ext == ".plantuml" || ext == ".mmd" || ext == ".mermaid") {
      if (ctx_->getSetting("external") != "true")
        throw std::runtime_error(
            "Enable external rendering for trusted files in Settings");
      auto exe = ext == ".pdf"                        ? "pdftoppm"
                 : ext == ".svg"                      ? "rsvg-convert"
                 : ext == ".mmd" || ext == ".mermaid" ? "mmdc"
                                                      : "plantuml";
      image =
          preview::externalImage(pathFromUtf8(path),
                                 ext == ".pdf" ? std::string()
                                 : fromDisk ? preview::read(pathFromUtf8(path))
                                            : text,
                                 ext, exe, std::stoi(ctx_->getSetting("page")));
    } else if (ext == ".sqlite" || ext == ".sqlite3" || ext == ".db")
      html = preview::sqliteView(pathFromUtf8(path)).html;
    else if (ext == ".bin" || ext == ".dat" || ext == ".exe" || ext == ".so" ||
             ext == ".dll")
      html = preview::hexView(
                 preview::readBounded(pathFromUtf8(path), 65536, true))
                 .html;
    else {
      if (fromDisk)
        text = preview::read(pathFromUtf8(path));
      if (ext == ".json" || ext == ".xml") {
        auto rows =
            ext == ".json" ? preview::jsonTree(text) : preview::xmlTree(text);
        std::string tree;
        for (auto &n : rows)
          tree += std::string(n.depth * 2, ' ') + n.label + "\n";
        html = "<html><body><pre>" + preview::escape(tree) +
               "</pre></body></html>";
      } else
        html = preview::render(ext, text, ctx_->getSetting("header") == "true")
                   .html;
    }
    ctx_->open("preview.editor", OpenMode::NewInstance);
  }

public:
  void registerSettings(Context &c) override {
    c.setting("header", "CSV first row is header", "bool", "true");
    c.setting("external", "Enable external rendering of trusted files", "bool",
              "false");
    c.setting("page", "PDF page", "string", "1");
  }
  void registerCommands(Context &c) override {
    c.command("preview.active", "Preview active file", [this](ViewId) {
      auto p = ctx_->metadata("document.path");
      if (p.empty())
        throw std::runtime_error("No active file");
      open(p, ctx_->metadata("document.text"), false);
    });
    c.command("preview.file", "Preview file",
              [this](ViewId v) { open(ctx_->value(v, "path"), "", true); });
    c.command("preview.open", "File Preview",
              [this](ViewId) { ctx_->open("preview.workspace"); });
  }
  void registerMenus(Context &c) override {
    c.menu("File", "preview.active");
    c.menu("Tools", "preview.open");
  }
  void registerWorkspace(Context &c) override {
    c.factory("preview.workspace", "File Preview", ViewLocation::Workspace,
              [this](ViewId v) {
                ctx_->textField(v, "path", "Path", "");
                ctx_->button(v, "open", "Preview file", "preview.file");
              });
  }
  void registerEditor(Context &c) override {
    c.factory("preview.editor", "File Preview", ViewLocation::Editor,
              [this](ViewId v) {
                if (!image.empty())
                  ctx_->image(v, "image", image);
                else
                  ctx_->control(v, DODEV2_HTML, "preview", "", html);
              });
  }
};
DODEV_EXPORT_PLUGIN(Preview)
