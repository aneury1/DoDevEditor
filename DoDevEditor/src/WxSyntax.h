#pragma once
#include <chrono>
#include <dodev/editor/SyntaxClassify.h>
#include <dodev/v2/Theme.h>
#include <map>
#include <set>
#include <wx/stc/stc.h>
#include <wx/wx.h>
namespace dodev::v2 {
namespace syn = dodev::syntax;
struct LexerSpec {
  int lexer = wxSTC_LEX_NULL;
  std::map<int, std::string> tokens;
};
inline LexerSpec lexerSpec(const std::string &lang) {
  LexerSpec s;
  auto add = [&](const char *category, std::initializer_list<int> ids) {
    for (int id : ids)
      s.tokens[id] = category;
  };
  if (lang == "c" || lang == "cpp" || lang == "java" || lang == "kotlin" ||
      lang == "csharp" || lang == "javascript" || lang == "typescript" ||
      lang == "go") {
    s.lexer = wxSTC_LEX_CPP;
    add("keyword", {wxSTC_C_WORD, wxSTC_C_WORD2});
    add("comment", {wxSTC_C_COMMENT, wxSTC_C_COMMENTLINE, wxSTC_C_COMMENTDOC,
                    wxSTC_C_COMMENTLINEDOC, wxSTC_C_COMMENTDOCKEYWORD,
                    wxSTC_C_COMMENTDOCKEYWORDERROR});
    add("string", {wxSTC_C_STRING, wxSTC_C_VERBATIM, wxSTC_C_STRINGRAW,
                   wxSTC_C_TRIPLEVERBATIM, wxSTC_C_HASHQUOTEDSTRING});
    add(lang == "javascript" || lang == "typescript" ? "string" : "character",
        {wxSTC_C_CHARACTER});
    add("regex", {wxSTC_C_REGEX});
    add("error", {wxSTC_C_STRINGEOL});
    add("comment", {wxSTC_C_PREPROCESSORCOMMENT});
    add("documentation", {wxSTC_C_PREPROCESSORCOMMENTDOC, wxSTC_C_COMMENTDOC,
                          wxSTC_C_COMMENTLINEDOC, wxSTC_C_COMMENTDOCKEYWORD,
                          wxSTC_C_COMMENTDOCKEYWORDERROR});
#ifdef wxSTC_C_ESCAPESEQUENCE
    add("escape", {wxSTC_C_ESCAPESEQUENCE});
#endif
#ifdef wxSTC_C_USERLITERAL
    add("literal", {wxSTC_C_USERLITERAL});
#endif
    add("type", {wxSTC_C_GLOBALCLASS});
    add("number", {wxSTC_C_NUMBER});
    add("operator", {wxSTC_C_OPERATOR});
    add("identifier", {wxSTC_C_IDENTIFIER});
    add("directive", {wxSTC_C_PREPROCESSOR});
  } else if (lang == "python") {
    s.lexer = wxSTC_LEX_PYTHON;
    add("keyword", {wxSTC_P_WORD, wxSTC_P_WORD2});
    add("comment", {wxSTC_P_COMMENTLINE, wxSTC_P_COMMENTBLOCK});
    add("string", {wxSTC_P_STRING, wxSTC_P_CHARACTER, wxSTC_P_TRIPLE,
                   wxSTC_P_TRIPLEDOUBLE});
    add("error", {wxSTC_P_STRINGEOL});
    add("number", {wxSTC_P_NUMBER});
    add("operator", {wxSTC_P_OPERATOR});
    add("identifier", {wxSTC_P_IDENTIFIER});
    add("type", {wxSTC_P_CLASSNAME});
    add("function", {wxSTC_P_DEFNAME});
    add("annotation", {wxSTC_P_DECORATOR});
  } else if (lang == "json") {
    s.lexer = wxSTC_LEX_JSON;
    add("literal", {wxSTC_JSON_KEYWORD, wxSTC_JSON_LDKEYWORD});
    add("property", {wxSTC_JSON_PROPERTYNAME});
    add("string", {wxSTC_JSON_STRING});
    add("escape", {wxSTC_JSON_ESCAPESEQUENCE});
    add("number", {wxSTC_JSON_NUMBER});
    add("operator", {wxSTC_JSON_OPERATOR});
    add("comment", {wxSTC_JSON_LINECOMMENT, wxSTC_JSON_BLOCKCOMMENT});
    add("error", {wxSTC_JSON_ERROR, wxSTC_JSON_STRINGEOL});
    add("link", {wxSTC_JSON_URI, wxSTC_JSON_COMPACTIRI});
  } else if (lang == "shell") {
    s.lexer = wxSTC_LEX_BASH;
    add("keyword", {wxSTC_SH_WORD});
    add("comment", {wxSTC_SH_COMMENTLINE});
    add("number", {wxSTC_SH_NUMBER});
    add("string", {wxSTC_SH_STRING, wxSTC_SH_CHARACTER, wxSTC_SH_BACKTICKS,
                   wxSTC_SH_HERE_Q});
    add("operator", {wxSTC_SH_OPERATOR});
    add("identifier", {wxSTC_SH_IDENTIFIER, wxSTC_SH_SCALAR, wxSTC_SH_PARAM});
    add("error", {wxSTC_SH_ERROR});
  } else if (lang == "sql") {
    s.lexer = wxSTC_LEX_SQL;
    add("keyword", {wxSTC_SQL_WORD, wxSTC_SQL_WORD2});
    add("comment",
        {wxSTC_SQL_COMMENT, wxSTC_SQL_COMMENTLINE, wxSTC_SQL_COMMENTDOC});
    add("string", {wxSTC_SQL_STRING, wxSTC_SQL_CHARACTER});
    add("number", {wxSTC_SQL_NUMBER});
    add("operator", {wxSTC_SQL_OPERATOR});
    add("identifier", {wxSTC_SQL_IDENTIFIER});
  } else if (lang == "xml" || lang == "html" || lang == "php") {
    s.lexer = lang == "xml" ? wxSTC_LEX_XML : wxSTC_LEX_HTML;
    add("tag", {wxSTC_H_TAG, wxSTC_H_TAGUNKNOWN, wxSTC_H_TAGEND});
    add("attribute", {wxSTC_H_ATTRIBUTE, wxSTC_H_ATTRIBUTEUNKNOWN});
    add("string", {wxSTC_H_DOUBLESTRING, wxSTC_H_SINGLESTRING, wxSTC_H_VALUE});
    add("number", {wxSTC_H_NUMBER});
    add("comment", {wxSTC_H_COMMENT});
    add("preprocessor", {wxSTC_H_XMLSTART, wxSTC_H_XMLEND});
    add("entity", {wxSTC_H_ENTITY});
    add("string", {wxSTC_HPHP_HSTRING, wxSTC_HPHP_SIMPLESTRING});
    add("keyword", {wxSTC_HPHP_WORD});
    add("number", {wxSTC_HPHP_NUMBER});
    add("variable", {wxSTC_HPHP_VARIABLE, wxSTC_HPHP_HSTRING_VARIABLE});
    add("comment", {wxSTC_HPHP_COMMENT, wxSTC_HPHP_COMMENTLINE});
    add("operator", {wxSTC_HPHP_OPERATOR});
  } else if (lang == "css") {
    s.lexer = wxSTC_LEX_CSS;
    add("tag", {wxSTC_CSS_TAG});
    add("identifier", {wxSTC_CSS_CLASS, wxSTC_CSS_ID, wxSTC_CSS_PSEUDOCLASS});
    add("property", {wxSTC_CSS_IDENTIFIER, wxSTC_CSS_UNKNOWN_IDENTIFIER});
    add("operator", {wxSTC_CSS_OPERATOR});
    add("comment", {wxSTC_CSS_COMMENT});
    add("string",
        {wxSTC_CSS_DOUBLESTRING, wxSTC_CSS_SINGLESTRING, wxSTC_CSS_VALUE});
    add("directive", {wxSTC_CSS_DIRECTIVE, wxSTC_CSS_IMPORTANT});
  } else if (lang == "yaml") {
    s.lexer = wxSTC_LEX_YAML;
    add("keyword", {wxSTC_YAML_KEYWORD});
    add("comment", {wxSTC_YAML_COMMENT});
    add("number", {wxSTC_YAML_NUMBER});
    add("property", {wxSTC_YAML_IDENTIFIER});
    add("operator", {wxSTC_YAML_OPERATOR});
    add("error", {wxSTC_YAML_ERROR});
    add("preprocessor", {wxSTC_YAML_REFERENCE, wxSTC_YAML_DOCUMENT});
    add("string", {wxSTC_YAML_TEXT});
  } else if (lang == "cmake") {
    s.lexer = wxSTC_LEX_CMAKE;
    add("comment", {wxSTC_CMAKE_COMMENT});
    add("string",
        {wxSTC_CMAKE_STRINGDQ, wxSTC_CMAKE_STRINGLQ, wxSTC_CMAKE_STRINGRQ});
    add("keyword",
        {wxSTC_CMAKE_COMMANDS, wxSTC_CMAKE_MACRODEF, wxSTC_CMAKE_WHILEDEF,
         wxSTC_CMAKE_FOREACHDEF, wxSTC_CMAKE_IFDEFINEDEF});
    add("identifier", {wxSTC_CMAKE_USERDEFINED});
    add("variable", {wxSTC_CMAKE_VARIABLE, wxSTC_CMAKE_STRINGVAR});
    add("property", {wxSTC_CMAKE_PARAMETERS});
    add("number", {wxSTC_CMAKE_NUMBER});
  } else if (lang == "make") {
    s.lexer = wxSTC_LEX_MAKEFILE;
    add("comment", {wxSTC_MAKE_COMMENT});
    add("preprocessor", {wxSTC_MAKE_PREPROCESSOR});
    add("identifier", {wxSTC_MAKE_IDENTIFIER});
    add("operator", {wxSTC_MAKE_OPERATOR});
    add("target", {wxSTC_MAKE_TARGET});
  } else if (lang == "lua") {
    s.lexer = wxSTC_LEX_LUA;
    add("keyword",
        {wxSTC_LUA_WORD, wxSTC_LUA_WORD2, wxSTC_LUA_WORD3, wxSTC_LUA_WORD4});
    add("comment",
        {wxSTC_LUA_COMMENT, wxSTC_LUA_COMMENTLINE, wxSTC_LUA_COMMENTDOC});
    add("string",
        {wxSTC_LUA_STRING, wxSTC_LUA_CHARACTER, wxSTC_LUA_LITERALSTRING});
    add("error", {wxSTC_LUA_STRINGEOL});
    add("label", {wxSTC_LUA_LABEL});
    add("directive", {wxSTC_LUA_PREPROCESSOR});
    add("number", {wxSTC_LUA_NUMBER});
    add("operator", {wxSTC_LUA_OPERATOR});
    add("identifier", {wxSTC_LUA_IDENTIFIER});
  } else if (lang == "rust") {
    s.lexer = wxSTC_LEX_RUST;
    add("keyword", {wxSTC_RUST_WORD, wxSTC_RUST_WORD2, wxSTC_RUST_WORD3});
    add("comment", {wxSTC_RUST_COMMENTBLOCK, wxSTC_RUST_COMMENTLINE});
    add("string", {wxSTC_RUST_STRING, wxSTC_RUST_STRINGR});
    add("documentation",
        {wxSTC_RUST_COMMENTBLOCKDOC, wxSTC_RUST_COMMENTLINEDOC});
    add("character", {wxSTC_RUST_CHARACTER, wxSTC_RUST_BYTECHARACTER});
    add("string", {wxSTC_RUST_BYTESTRING, wxSTC_RUST_BYTESTRINGR});
    add("macro", {wxSTC_RUST_MACRO});
    add("label", {wxSTC_RUST_LIFETIME});
    add("error", {wxSTC_RUST_LEXERROR});
    add("number", {wxSTC_RUST_NUMBER});
    add("operator", {wxSTC_RUST_OPERATOR});
    add("identifier", {wxSTC_RUST_IDENTIFIER});
  } else if (lang == "ruby") {
    s.lexer = wxSTC_LEX_RUBY;
    add("keyword", {wxSTC_RB_WORD, wxSTC_RB_WORD_DEMOTED});
    add("comment", {wxSTC_RB_COMMENTLINE});
    add("documentation", {wxSTC_RB_POD});
    add("number", {wxSTC_RB_NUMBER});
    add("string",
        {wxSTC_RB_STRING, wxSTC_RB_CHARACTER, wxSTC_RB_BACKTICKS,
         wxSTC_RB_HERE_Q, wxSTC_RB_HERE_QQ, wxSTC_RB_HERE_QX, wxSTC_RB_STRING_Q,
         wxSTC_RB_STRING_QQ, wxSTC_RB_STRING_QX, wxSTC_RB_STRING_QW});
    add("regex", {wxSTC_RB_REGEX, wxSTC_RB_STRING_QR});
    add("type", {wxSTC_RB_CLASSNAME});
    add("namespace", {wxSTC_RB_MODULE_NAME});
    add("function", {wxSTC_RB_DEFNAME});
    add("operator", {wxSTC_RB_OPERATOR});
    add("identifier", {wxSTC_RB_IDENTIFIER});
    add("variable",
        {wxSTC_RB_GLOBAL, wxSTC_RB_INSTANCE_VAR, wxSTC_RB_CLASS_VAR});
    add("literal", {wxSTC_RB_SYMBOL});
    add("error", {wxSTC_RB_ERROR});
  } else if (lang == "perl") {
    s.lexer = wxSTC_LEX_PERL;
    add("keyword", {wxSTC_PL_WORD});
    add("comment", {wxSTC_PL_COMMENTLINE});
    add("documentation", {wxSTC_PL_POD, wxSTC_PL_POD_VERB});
    add("number", {wxSTC_PL_NUMBER});
    add("string",
        {wxSTC_PL_STRING, wxSTC_PL_CHARACTER, wxSTC_PL_BACKTICKS,
         wxSTC_PL_HERE_Q, wxSTC_PL_HERE_QQ, wxSTC_PL_HERE_QX, wxSTC_PL_STRING_Q,
         wxSTC_PL_STRING_QQ, wxSTC_PL_STRING_QX, wxSTC_PL_STRING_QW});
    add("regex", {wxSTC_PL_REGEX, wxSTC_PL_REGSUBST, wxSTC_PL_STRING_QR});
    add("operator", {wxSTC_PL_OPERATOR});
    add("punctuation", {wxSTC_PL_PUNCTUATION});
    add("directive", {wxSTC_PL_PREPROCESSOR});
    add("identifier", {wxSTC_PL_IDENTIFIER});
    add("variable",
        {wxSTC_PL_SCALAR, wxSTC_PL_ARRAY, wxSTC_PL_HASH, wxSTC_PL_SYMBOLTABLE,
         wxSTC_PL_STRING_VAR, wxSTC_PL_VARIABLE_INDEXER});
    add("error", {wxSTC_PL_ERROR});
  } else if (lang == "powershell") {
    s.lexer = wxSTC_LEX_POWERSHELL;
    add("comment", {wxSTC_POWERSHELL_COMMENT, wxSTC_POWERSHELL_COMMENTSTREAM});
    add("documentation", {wxSTC_POWERSHELL_COMMENTDOCKEYWORD});
    add("string",
        {wxSTC_POWERSHELL_STRING, wxSTC_POWERSHELL_CHARACTER,
         wxSTC_POWERSHELL_HERE_STRING, wxSTC_POWERSHELL_HERE_CHARACTER});
    add("number", {wxSTC_POWERSHELL_NUMBER});
    add("variable", {wxSTC_POWERSHELL_VARIABLE});
    add("operator", {wxSTC_POWERSHELL_OPERATOR});
    add("identifier", {wxSTC_POWERSHELL_IDENTIFIER});
    add("keyword", {wxSTC_POWERSHELL_KEYWORD});
    add("functionCall", {wxSTC_POWERSHELL_CMDLET, wxSTC_POWERSHELL_ALIAS});
    add("function", {wxSTC_POWERSHELL_FUNCTION});
  } else if (lang == "ini") {
    s.lexer = wxSTC_LEX_PROPERTIES;
    add("comment", {wxSTC_PROPS_COMMENT});
    add("heading", {wxSTC_PROPS_SECTION});
    add("operator", {wxSTC_PROPS_ASSIGNMENT});
    add("property", {wxSTC_PROPS_KEY});
    add("string", {wxSTC_PROPS_DEFVAL});
  } else if (lang == "batch") {
    s.lexer = wxSTC_LEX_BATCH;
    add("comment", {wxSTC_BAT_COMMENT});
    add("keyword", {wxSTC_BAT_WORD});
    add("label", {wxSTC_BAT_LABEL});
    add("directive", {wxSTC_BAT_HIDE});
    add("functionCall", {wxSTC_BAT_COMMAND});
    add("variable", {wxSTC_BAT_IDENTIFIER});
    add("operator", {wxSTC_BAT_OPERATOR});
  } else if (lang == "diff") {
    s.lexer = wxSTC_LEX_DIFF;
    add("comment", {wxSTC_DIFF_COMMENT});
    add("directive", {wxSTC_DIFF_COMMAND});
    add("heading", {wxSTC_DIFF_HEADER});
    add("number", {wxSTC_DIFF_POSITION});
    add("added", {wxSTC_DIFF_ADDED});
    add("deleted", {wxSTC_DIFF_DELETED});
    add("changed", {wxSTC_DIFF_CHANGED});
  } else if (lang == "markdown") {
    s.lexer = wxSTC_LEX_MARKDOWN;
    add("heading", {wxSTC_MARKDOWN_HEADER1, wxSTC_MARKDOWN_HEADER2,
                    wxSTC_MARKDOWN_HEADER3, wxSTC_MARKDOWN_HEADER4,
                    wxSTC_MARKDOWN_HEADER5, wxSTC_MARKDOWN_HEADER6});
    add("string",
        {wxSTC_MARKDOWN_CODE, wxSTC_MARKDOWN_CODE2, wxSTC_MARKDOWN_CODEBK});
    add("link", {wxSTC_MARKDOWN_LINK});
    add("operator", {wxSTC_MARKDOWN_STRONG1, wxSTC_MARKDOWN_STRONG2,
                     wxSTC_MARKDOWN_EM1, wxSTC_MARKDOWN_EM2});
  }
  return s;
}
inline void nativeLexer(wxStyledTextCtrl *e, const std::string &lang) {
  auto spec = lexerSpec(lang);
  e->SetLexer(spec.lexer);
  for (int i = 0; i < 9; ++i)
    e->SetKeyWords(i, wxEmptyString);
  e->SetKeyWords(0, wxString::FromUTF8(syn::language(lang).keywords));
  if (lang == "php")
    e->SetKeyWords(4, wxString::FromUTF8(syn::language(lang).keywords));
  if (lang == "cmake")
    e->SetKeyWords(
        1, "PUBLIC PRIVATE INTERFACE STATIC SHARED MODULE OBJECT IMPORTED "
           "GLOBAL REQUIRED QUIET CONFIG COMPONENTS DESTINATION FILES TARGETS "
           "RUNTIME LIBRARY ARCHIVE COMMAND WORKING_DIRECTORY VERBATIM CACHE "
           "FORCE PARENT_SCOPE BOOL STRING PATH FILEPATH INTERNAL");
  if (lang == "powershell")
    e->SetKeyWords(1,
                   "write-output write-host get-item get-childitem set-item "
                   "new-item remove-item get-content set-content get-command "
                   "invoke-command invoke-restmethod invoke-webrequest "
                   "start-process stop-process get-process");
  e->SetProperty(
      "lexer.cpp.backquoted.strings",
      lang == "javascript" || lang == "typescript" || lang == "go" ? "1" : "0");
  e->SetProperty("lexer.cpp.triplequoted.strings",
                 lang == "kotlin" || lang == "java" ? "1" : "0");
  e->SetProperty("fold", "1");
  e->SetProperty("styling.within.preprocessor", "1");
  e->SetProperty("lexer.cpp.escape.sequence", "1");
  e->SetProperty("lexer.cpp.track.preprocessor", "0");
  e->SetProperty("lexer.cpp.update.preprocessor", "0");
  e->SetProperty("lexer.json.allow.comments", "1");
}
inline wxColour syntaxWx(const std::string &s) {
  return wxColour(wxString::FromUTF8(s.c_str()));
}
inline std::string categoryColor(const Roles &p, const std::string &c) {
  if (c == "keyword" || c == "directive" || c == "preprocessor" ||
      c == "heading")
    return p.at("syntax.keyword");
  if (c == "comment" || c == "documentation")
    return p.at("syntax.comment");
  if (c == "string" || c == "character" || c == "regex" || c == "link")
    return p.at("syntax.string");
  auto bg = theme::parse(p.at("editor.background"), {0, 0, 0});
  bool dark = theme::luminance(bg) < 0.4;
  std::string value = p.at("editor.foreground");
  if (c == "number" || c == "literal" || c == "constant")
    value = dark ? "#B5CEA8" : "#175A38";
  else if (c == "function" || c == "functionCall" || c == "target")
    value = dark ? "#DCDCAA" : "#795E26";
  else if (c == "type" || c == "namespace" || c == "tag")
    value = dark ? "#4EC9B0" : "#267F99";
  else if (c == "macro" || c == "annotation" || c == "escape" || c == "entity")
    value = dark ? "#C586C0" : "#9B2393";
  else if (c == "property" || c == "attribute" || c == "variable")
    value = dark ? "#9CDCFE" : "#164F83";
  else if (c == "added")
    value = dark ? "#9CDC8C" : "#146B2A";
  else if (c == "changed")
    value = dark ? "#DCDCAA" : "#795E26";
  else if (c == "error" || c == "deleted")
    value = dark ? "#F48771" : "#B00020";
  return hex(theme::readable(theme::parse(value, bg), bg));
}
class SyntaxEditor : public wxStyledTextCtrl {
  std::string lang_ = "text", theme_, signature_;
  Roles palette_;
  Json rules_;
  wxFont font_;
  LexerSpec spec_;
  bool dirty_ = true, overlay_ = false, enabled_ = true, rendering_ = false;
  std::chrono::steady_clock::time_point changed_{};
  std::map<std::string, int> extra_, exact_;
  std::set<int> strikes_;
  static constexpr int limit = 512 * 1024, indicator = 24;
  void applyStyle(int id, const std::string &cat,
                  const std::string &word = {}) {
    auto r = syn::resolve(rules_, theme_, lang_, cat, word);
    auto f = font_;
    if (r["fontFamily"].isString())
      f.SetFaceName(wxString::FromUTF8(r["fontFamily"].string().c_str()));
    StyleSetFont(id, f);
    auto bg = theme::parse(
        r["background"].string(palette_.at("editor.background")), {0, 0, 0});
    auto fg = theme::readable(
        theme::parse(r["foreground"].string(categoryColor(palette_, cat)), bg),
        bg);
    StyleSetForeground(id, syntaxWx(hex(fg)));
    StyleSetBackground(id, syntaxWx(hex(bg)));
    if (r["fontSize"].isNumber())
      StyleSetSize(id, r["fontSize"].integer());
    if (r["fontWeight"].isNumber())
      StyleSetWeight(id, r["fontWeight"].integer());
    StyleSetItalic(id, r["italic"].boolean());
    StyleSetUnderline(id, r["underline"].boolean());
    if (r["strike"].boolean())
      strikes_.insert(id);
  }
  void configure() {
    strikes_.clear();
    extra_.clear();
    exact_.clear();
    StyleSetFont(wxSTC_STYLE_DEFAULT, font_);
    StyleSetForeground(wxSTC_STYLE_DEFAULT,
                       syntaxWx(palette_.at("editor.foreground")));
    StyleSetBackground(wxSTC_STYLE_DEFAULT,
                       syntaxWx(palette_.at("editor.background")));
    applyStyle(wxSTC_STYLE_DEFAULT, "default");
    StyleClearAll();
    applyStyle(0, "default");
    for (auto &k : spec_.tokens)
      if (k.first < 160 && (k.first < 32 || k.first > 39))
        applyStyle(k.first, k.second);
    int id = 160;
    for (auto &c : syn::categories()) {
      extra_[c] = id;
      applyStyle(id++, c);
    }
    for (auto &w : syn::keywordOverrides(rules_, theme_, lang_)) {
      if (id > 255)
        break;
      exact_[w] = id;
      applyStyle(id++,
                 lang_ == "json"
                     ? "literal"
                     : syn::classifyWord(lang_, w, 0, w.size(), "keyword"),
                 w);
    }
    IndicatorSetStyle(indicator, wxSTC_INDIC_STRIKE);
    IndicatorSetForeground(indicator,
                           syntaxWx(palette_.at("editor.foreground")));
  }
  void render() {
    if (palette_.empty() || rendering_)
      return;
    rendering_ = true;
    struct Reset {
      bool &b;
      ~Reset() { b = false; }
    } reset{rendering_};
    dirty_ = false;
    bool use = enabled_ && GetLength() <= limit &&
               (syn::codeLanguage(lang_) || !exact_.empty());
    if (use != overlay_) {
      overlay_ = use;
      if (use)
        SetLexer(wxSTC_LEX_CONTAINER);
      else if (enabled_)
        nativeLexer(this, lang_);
      else
        SetLexer(wxSTC_LEX_NULL);
      ClearDocumentStyle();
    }
    if (!enabled_) {
      SetLexer(wxSTC_LEX_NULL);
      ClearDocumentStyle();
    } else if (overlay_) {
      wxStyledTextCtrl shadow(GetParent(), wxID_ANY, wxDefaultPosition,
                              wxSize(1, 1));
      shadow.Hide();
      shadow.SetCodePage(wxSTC_CP_UTF8);
      nativeLexer(&shadow, lang_);
      shadow.SetText(GetText());
      shadow.Colourise(0, -1);
      auto raw = GetText().ToUTF8();
      int n = GetLength();
      if (n == 0) {
        Refresh(false);
        return;
      }
      auto styled = shadow.GetStyledText(0, n);
      if (!raw.data() || raw.length() != size_t(n) ||
          styled.GetDataLen() < 2 * size_t(n)) {
        overlay_ = false;
        nativeLexer(this, lang_);
        ClearDocumentStyle();
        Colourise(0, -1);
        return;
      }
      auto bytes = static_cast<const unsigned char *>(styled.GetData());
      auto styleAt = [&](int i) { return int(bytes[2 * size_t(i) + 1]); };
      std::string_view text(raw.data(), raw.length());
      std::vector<char> styles(n);
      std::set<std::string> macros;
      if (lang_ == "c" || lang_ == "cpp" || lang_ == "csharp")
        for (int i = 0; i < n; ++i) {
          if (text[i] != '#' || (styleAt(i) & 63) != wxSTC_C_PREPROCESSOR)
            continue;
          size_t p = i + 1;
          while (p < text.size() && (text[p] == ' ' || text[p] == '\t'))
            ++p;
          if (text.substr(p, 6) != "define" || p + 6 >= text.size() ||
              syn::wordChar(text[p + 6]))
            continue;
          p += 6;
          while (p < text.size() && (text[p] == ' ' || text[p] == '\t'))
            ++p;
          auto q = p;
          while (q < text.size() && syn::wordChar(text[q]))
            ++q;
          if (q > p)
            macros.emplace(text.substr(p, q - p));
        }
      for (int i = 0; i < n;) {
        int st = styleAt(i);
        int end = i + 1;
        while (end < n && styleAt(end) == st)
          ++end;
        auto it = spec_.tokens.find(st);
        std::string cat = it == spec_.tokens.end() ? "default" : it->second;
        if (cat == "keyword" || cat == "literal" || cat == "identifier" ||
            cat == "function" || cat == "type" || cat == "variable" ||
            cat == "operator" || (cat == "default" && lang_ == "cmake")) {
          for (int p = i; p < end;) {
            int q = p + 1;
            auto c = cat;
            int style = st;
            if (syn::wordChar(static_cast<unsigned char>(text[p])) &&
                (cat != "default" || lang_ == "cmake")) {
              while (q < end &&
                     syn::wordChar(static_cast<unsigned char>(text[q])))
                ++q;
              auto w = std::string(text.substr(p, q - p));
              auto found = exact_.find(
                  lang_ == "cmake" || lang_ == "sql" ? syn::lower(w) : w);
              if ((cat == "keyword" || cat == "literal" || cat == "type") &&
                  found != exact_.end())
                style = found->second;
              else if (syn::codeLanguage(lang_)) {
                c = syn::classifyWord(lang_, text, p, q,
                                      cat == "default" ? "identifier" : cat,
                                      macros);
                if (c != cat)
                  style = extra_.at(c);
              }
            } else if ((cat == "operator" ||
                        (cat == "default" && lang_ == "cmake")) &&
                       std::string_view("(){}[];,:").find(text[p]) !=
                           std::string_view::npos)
              style = extra_.at("punctuation");
            std::fill(styles.begin() + p, styles.begin() + q,
                      static_cast<char>(style));
            p = q;
          }
        } else
          std::fill(styles.begin() + i, styles.begin() + end,
                    static_cast<char>(st));
        i = end;
      }
      StartStyling(0);
      SetStyleBytes(n, styles.data());
      for (int i = 0; i < GetLineCount(); ++i)
        SetFoldLevel(i, shadow.GetFoldLevel(i));
    } else
      Colourise(0, -1);
    SetIndicatorCurrent(indicator);
    IndicatorClearRange(0, GetLength());
    if (!strikes_.empty() && GetLength() <= limit)
      for (int i = 0; i < GetLength();) {
        int st = GetStyleAt(i) & 255;
        int end = i + 1;
        while (end < GetLength() && (GetStyleAt(end) & 255) == st)
          ++end;
        if (strikes_.count(st))
          IndicatorFillRange(i, end - i);
        i = end;
      }
    Refresh(false);
  }

public:
  SyntaxEditor(wxWindow *parent, wxWindowID id) : wxStyledTextCtrl(parent, id) {
    SetCodePage(wxSTC_CP_UTF8);
    Bind(wxEVT_STC_MODIFIED, [this](wxStyledTextEvent &e) {
      if (!rendering_ && (e.GetModificationType() &
                          (wxSTC_MOD_INSERTTEXT | wxSTC_MOD_DELETETEXT))) {
        dirty_ = true;
        changed_ = std::chrono::steady_clock::now();
      }
      e.Skip();
    });
  }
  void setLanguage(const std::string &l) {
    if (lang_ == l)
      return;
    lang_ = l;
    spec_ = lexerSpec(l);
    signature_.clear();
    overlay_ = false;
    if (enabled_)
      nativeLexer(this, l);
    dirty_ = true;
  }
  void applySyntax(const Roles &roles, const std::string &name,
                   const Json &rules, const wxFont &font, bool enabled = true) {
    auto fontDesc = font.GetNativeFontInfoDesc().ToUTF8();
    auto sig = name + rules.dump(0) +
               std::string(fontDesc.data() ? fontDesc.data() : "") +
               (enabled ? "1" : "0") + lang_;
    if (sig == signature_)
      return;
    signature_ = sig;
    palette_ = roles;
    theme_ = name;
    rules_ = rules;
    font_ = font;
    enabled_ = enabled;
    spec_ = lexerSpec(lang_);
    overlay_ = false;
    if (enabled_)
      nativeLexer(this, lang_);
    else
      SetLexer(wxSTC_LEX_NULL);
    configure();
    StyleSetForeground(wxSTC_STYLE_LINENUMBER,
                       syntaxWx(roles.at("editor.lineNumber")));
    StyleSetBackground(wxSTC_STYLE_LINENUMBER,
                       syntaxWx(roles.at("panel.background")));
    SetCaretForeground(syntaxWx(roles.at("editor.caret")));
    SetSelBackground(true, syntaxWx(roles.at("selection.background")));
    SetSelForeground(true, syntaxWx(roles.at("selection.foreground")));
    SetFoldMarginColour(true, syntaxWx(roles.at("panel.background")));
    SetFoldMarginHiColour(true, syntaxWx(roles.at("panel.background")));
    render();
  }
  void refreshSyntax() { render(); }
  void pollSyntax() {
    if (dirty_ && std::chrono::steady_clock::now() - changed_ >
                      std::chrono::milliseconds(250)) {
      if (overlay_ ||
          (enabled_ && GetLength() <= limit &&
           (syn::codeLanguage(lang_) || !exact_.empty() || !strikes_.empty())))
        render();
      else
        dirty_ = false;
    }
  }
};
} // namespace dodev::v2
