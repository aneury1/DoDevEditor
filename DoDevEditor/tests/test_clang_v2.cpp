#include <dodev/v2/Host.h>
#include <dodev/v2/Utf8Path.h>
#include <iostream>
#include <stdexcept>
using namespace dodev::v2;
#define CHECK(x)                                                               \
  if (!(x))                                                                    \
  throw std::runtime_error(#x)
int main(int argc, char **argv) {
  try {
    if (argc != 4)
      return 2;
    Host h(argv[2]);
    std::string err;
    CHECK(h.load(argv[1], err));
    auto id = "com.dodev.clangformat";
    CHECK(h.setSetting(id, "executable", argv[3]));
    CHECK(h.setSetting(id, "style", "file"));
    CHECK(h.setSetting(id, "autoFormat", "false"));
    auto filename = pathToUtf8(fs::path(argv[2]) / "with spaces.cpp");
    h.document(filename, "int  x;\n", true);
    CHECK(h.execute("clang.format"));
    CHECK(h.documentDirty());
    CHECK(h.metadata("document.text") == "int x;\n");
    h.document(filename, "int  x;\n", true);
    CHECK(h.setSetting(id, "autoFormat", "true"));
    h.emit("document.saving", filename);
    CHECK(h.documentDirty());
    CHECK(h.metadata("document.text") == "int x;\n");
    h.document(filename, "int  x;\n", true);
    CHECK(h.setSetting(id, "style", "fail"));
    CHECK(!h.execute("clang.format"));
    CHECK(!h.documentDirty());
    CHECK(h.metadata("document.text") == "int  x;\n");
    return 0;
  } catch (const std::exception &e) {
    std::cerr << e.what() << '\n';
    return 1;
  }
}
