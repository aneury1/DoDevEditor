#include "Common.h"
#include "Formatter.h"
class Clang final : public Plugin {
  void format() {
    auto p = ctx_->metadata("document.path");
    if (p.empty() ||
        !clangformat::supports(ctx_->getSetting("extensions"), pathFromUtf8(p)))
      return;
    auto s = ctx_->metadata("document.text");
    auto x =
        clangformat::format(ctx_->getSetting("executable"),
                            ctx_->getSetting("style"), pathFromUtf8(p), s, 10);
    if (x != s)
      ctx_->replaceDocument(x);
  }

public:
  void registerSettings(Context &c) override {
    c.setting("autoFormat", "Autoformat on save", "bool", "false");
    c.setting("executable", "clang-format executable", "string",
              "clang-format");
    c.setting("style", "Style", "string", "file");
    c.setting("extensions", "File extensions", "string",
              ".c,.cpp,.h,.hpp,.cc,.cxx,.java,.js,.ts,.json");
  }
  void registerCommands(Context &c) override {
    c.command("clang.format", "Format Document with Clang",
              [this](ViewId) { format(); });
  }
  void registerMenus(Context &c) override {
    c.menu("Edit", "clang.format");
    c.menu("Editor.Context", "clang.format");
  }
  void registerEvents(Context &c) override {
    c.subscribe("document.saving", [this](auto, auto) {
      if (ctx_->getSetting("autoFormat") == "true")
        format();
    });
  }
};
DODEV_EXPORT_PLUGIN(Clang)
