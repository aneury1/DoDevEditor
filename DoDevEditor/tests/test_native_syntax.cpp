#include "WxSyntax.h"
#include <iostream>
#include <stdexcept>
using namespace dodev::v2;
class SyntaxTestApp : public wxApp {
public:
  bool OnInit() override { return true; }
};
wxIMPLEMENT_APP_NO_MAIN(SyntaxTestApp);
#define CHECK(x)                                                               \
  do {                                                                         \
    if (!(x))                                                                  \
      throw std::runtime_error(#x);                                            \
  } while (0)
static void verify(wxFrame *frame) {
  auto *editor = new SyntaxEditor(frame, wxID_ANY);
  auto roles = makeRoles(palettes[0]);
  auto font = wxFont(wxFontInfo(11).Family(wxFONTFAMILY_TELETYPE));
  dodev::Json rules = dodev::Json::object();
  for (auto &language : syn::languages()) {
    editor->setLanguage(language.id);
    editor->SetText(wxString::FromUTF8(language.sample));
    editor->applySyntax(roles, palettes[0].name, rules, font);
    editor->refreshSyntax();
    CHECK(editor->GetText() == wxString::FromUTF8(language.sample));
    for (int i = 0; i < editor->GetLength(); ++i) {
      auto style = editor->GetStyleAt(i);
      auto fg = editor->StyleGetForeground(style),
           bg = editor->StyleGetBackground(style);
      CHECK(fg.IsOk() && bg.IsOk());
    }
  }
  std::string source =
      "#define LIMIT 42\nint run() { return LIMIT; }\nint main() { return "
      "run(); }\nconst char* s = \"hello\";\n// comment\n";
  editor->setLanguage("cpp");
  editor->SetText(wxString::FromUTF8(source.c_str()));
  editor->applySyntax(roles, palettes[0].name, rules, font);
  editor->refreshSyntax();
  auto at = [&](const std::string &word, size_t start = 0) {
    auto pos = source.find(word, start);
    CHECK(pos != std::string::npos);
    return editor->GetStyleAt(int(pos));
  };
  CHECK(at("run") != at("run", source.find("main")));
  CHECK(at("int") != at("return"));
  CHECK(at("hello") != at("comment"));
  CHECK(at("LIMIT", source.find("return")) != at("return"));
  dodev::Json rule = dodev::Json::object();
  rule["fontSize"] = 19;
  rule["fontWeight"] = 700;
  rule["underline"] = true;
  syn::setRule(rules, "", "cpp", "keyword", "return", rule);
  editor->applySyntax(roles, palettes[0].name, rules, font);
  CHECK(editor->StyleGetSize(at("return")) == 19);
  CHECK(editor->StyleGetUnderline(at("return")));
  CHECK(editor->GetText() == wxString::FromUTF8(source.c_str()));
  editor->SetText(wxString(' ', 530000) + "int value;");
  editor->refreshSyntax();
  CHECK(editor->GetLexer() == wxSTC_LEX_CPP);
  editor->SetText("int value;");
  editor->refreshSyntax();
  CHECK(editor->GetLexer() == wxSTC_LEX_CONTAINER);
  editor->applySyntax(roles, palettes[0].name, rules, font, false);
  CHECK(editor->GetLexer() == wxSTC_LEX_NULL);
}
int main(int argc, char **argv) {
  if (!wxEntryStart(argc, argv))
    return 1;
  if (!wxTheApp->CallOnInit()) {
    wxEntryCleanup();
    return 1;
  }
  auto *frame = new wxFrame(nullptr, wxID_ANY, "Native syntax regression");
  int result = 0;
  try {
    verify(frame);
  } catch (const std::exception &e) {
    std::cerr << e.what() << '\n';
    result = 1;
  }
  delete frame;
  wxTheApp->OnExit();
  wxEntryCleanup();
  return result;
}
