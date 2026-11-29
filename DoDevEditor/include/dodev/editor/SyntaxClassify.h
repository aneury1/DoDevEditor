#pragma once
#include "SyntaxRules.h"
#include <set>
#include <string_view>
namespace dodev::syntax {
inline bool codeLanguage(const std::string &l) {
  return l == "c" || l == "cpp" || l == "csharp" || l == "java" ||
         l == "javascript" || l == "typescript" || l == "kotlin" || l == "go" ||
         l == "python" || l == "lua" || l == "rust" || l == "cmake" ||
         l == "ruby" || l == "perl" || l == "sql";
}
inline bool wordChar(unsigned char c) {
  return std::isalnum(c) || c == '_' || c == '$' || c >= 128;
}
inline bool inWords(std::string_view words, std::string_view word) {
  size_t p = 0;
  while (p < words.size()) {
    auto q = words.find(' ', p);
    if (q == std::string_view::npos)
      q = words.size();
    if (words.substr(p, q - p) == word)
      return true;
    p = q + 1;
  }
  return false;
}
inline std::string previousWord(std::string_view text, size_t p) {
  while (p && std::isspace(static_cast<unsigned char>(text[p - 1])))
    --p;
  auto e = p;
  while (p && wordChar(static_cast<unsigned char>(text[p - 1])))
    --p;
  return std::string(text.substr(p, e - p));
}
inline bool upperConstant(std::string_view w) {
  bool letter = false;
  for (unsigned char c : w) {
    if (std::islower(c))
      return false;
    if (std::isupper(c))
      letter = true;
    else if (!std::isdigit(c) && c != '_')
      return false;
  }
  return letter && w.size() > 1;
}
inline bool builtinType(std::string_view w) {
  return inWords(
      "void bool boolean byte sbyte char char8_t char16_t char32_t wchar_t "
      "short ushort int uint long ulong float double decimal signed unsigned "
      "string object dynamic auto size_t ssize_t int8_t int16_t int32_t "
      "int64_t uint8_t uint16_t uint32_t uint64_t int8 int16 int32 int64 uint8 "
      "uint16 uint32 uint64 float32 float64 complex64 complex128 rune usize "
      "isize i8 i16 i32 i64 i128 u8 u16 u32 u64 u128 f32 f64 str number never "
      "any unknown bigint symbol String Boolean Integer Double Float Long Byte "
      "Short List Map Set Array Object dict tuple list bytes int bool str",
      w);
}
// Native lexer identifies comments/strings before this refinement. Names are
// lexical heuristics, not semantic resolution. The caller supplies real macro
// definitions.
inline std::string classifyWord(const std::string &lang, std::string_view text,
                                size_t start, size_t end,
                                const std::string &base,
                                const std::set<std::string> &macros = {}) {
  if (end <= start || end > text.size())
    return base;
  auto word = text.substr(start, end - start);
  auto normalized = lang == "sql" || lang == "cmake" ? lower(std::string(word))
                                                     : std::string(word);
  auto prev = previousWord(text, start);
  size_t next = end;
  while (next < text.size() &&
         std::isspace(static_cast<unsigned char>(text[next])))
    ++next;
  size_t before = start;
  while (before && std::isspace(static_cast<unsigned char>(text[before - 1])))
    --before;
  if (base == "keyword" || base == "identifier" || base == "function" ||
      base == "type" || base == "variable") {
    if (inWords("true false null nullptr nil None True False NULL undefined "
                "NaN Infinity",
                normalized))
      return "literal";
    if (macros.count(std::string(word)) ||
        inWords(
            "__FILE__ __LINE__ __DATE__ __TIME__ __cplusplus __STDC__ __func__",
            word))
      return "macro";
    if (builtinType(word) && lang != "cmake" && lang != "sql")
      return "type";
    if (lang == "cmake" &&
        inWords("on off yes no true false notfound", normalized))
      return "literal";
    if (base == "keyword")
      return lang == "cmake" && next < text.size() && text[next] == '(' &&
                     !inWords("if else elseif endif foreach endforeach while "
                              "endwhile function endfunction macro endmacro "
                              "block endblock return break continue",
                              lower(std::string(word)))
                 ? "functionCall"
                 : "keyword";
    if (base == "function" || base == "type")
      return base;
    if (lang == "cmake") {
      auto declaration = before && text[before - 1] == '('
                             ? previousWord(text, before - 1)
                             : prev;
      if (inWords("function macro", lower(declaration)))
        return lower(declaration) == "macro" ? "macro" : "function";
    }
    if (lang == "cmake" && next < text.size() && text[next] == '(')
      return "functionCall";
    if (lang == "cmake" && word.size() > 0 && word.front() == '$')
      return "variable";
    if (lang == "sql") {
      if (next < text.size() && text[next] == '(')
        return "functionCall";
      return "identifier";
    }
    if (inWords("class struct enum interface trait record type union", prev))
      return "type";
    if (inWords("namespace package module", prev))
      return "namespace";
    if (before && text[before - 1] == '@')
      return "annotation";
    if (lang == "rust" && next < text.size() && text[next] == '!')
      return "macro";
    if (next < text.size() && text[next] == '(') {
      if (inWords("def function fun func fn", prev) || builtinType(prev))
        return "function";
      return "functionCall";
    }
    if (before && (text[before - 1] == '.' ||
                   (before >= 2 && text.substr(before - 2, 2) == "->")))
      return "property";
    if (upperConstant(word))
      return "constant";
    if (lang == "cmake")
      return "identifier";
    if (!word.empty() && std::isupper(static_cast<unsigned char>(word[0])) &&
        word.size() > 1)
      return "type";
    if (builtinType(prev) || inWords("let var val local my our const", prev) ||
        (!word.empty() && word.front() == '$'))
      return "variable";
    return base == "variable" ? base : "identifier";
  }
  return base;
}
} // namespace dodev::syntax
