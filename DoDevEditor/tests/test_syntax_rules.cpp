#include <dodev/editor/SyntaxClassify.h>
#include <dodev/v2/CoreSettings.h>
#include <dodev/v2/Theme.h>
#include <fstream>
#include <iostream>
#include <stdexcept>
using namespace dodev;
namespace syn = dodev::syntax;
#define CHECK(x)                                                               \
  do {                                                                         \
    if (!(x))                                                                  \
      throw std::runtime_error(#x);                                            \
  } while (0)
int main(int argc, char **argv) {
  try {
    CHECK(argc == 2);
    auto p = std::filesystem::path(argv[1]);
    std::set<std::string> ids;
    for (auto &l : syn::languages()) {
      CHECK(ids.insert(l.id).second);
      if (std::string(l.id) != "text") {
        std::string ext(l.extensions);
        CHECK(syn::detect("example" + ext.substr(0, ext.find(' '))) == l.id);
      }
      CHECK(*l.sample);
    }
    CHECK(ids.size() == 29);
    CHECK(syn::detect("CMakeLists.txt") == "cmake");
    CHECK(syn::detect("Makefile") == "make");
    CHECK(syn::detect("file.C") == "cpp");
    CHECK(syn::detect("Gemfile") == "ruby");
    CHECK(syn::detect("unknown.bin") == "text");
    auto test = [](const char *l, std::string text, std::string word,
                   std::string base, std::string expected,
                   std::set<std::string> macros = {}) {
      auto start = text.find(word);
      CHECK(start != std::string::npos);
      auto actual =
          syn::classifyWord(l, text, start, start + word.size(), base, macros);
      if (actual != expected)
        throw std::runtime_error(std::string(l) + ":" + word + ": expected " +
                                 expected + ", got " + actual);
    };
    test("cpp", "int run()", "run", "identifier", "function");
    test("cpp", "return run()", "run", "identifier", "functionCall");
    test("cpp", "return LIMIT", "LIMIT", "identifier", "macro", {"LIMIT"});
    test("c", "int value = 42;", "value", "identifier", "variable");
    test("csharp", "bool enabled = true;", "true", "keyword", "literal");
    test("java", "class Demo {", "Demo", "identifier", "type");
    test("javascript", "function greet()", "greet", "identifier", "function");
    test("javascript", "obj.run()", "run", "identifier", "functionCall");
    test("javascript", "obj.value", "value", "identifier", "property");
    test("python", "return None", "None", "keyword", "literal");
    test("python", "print(value)", "print", "identifier", "functionCall");
    test("cmake", "ADD_LIBRARY(x)", "ADD_LIBRARY", "keyword", "functionCall");
    test("cmake", "macro(hello)", "hello", "identifier", "macro");
    test("cmake", "set(FLAG ON)", "ON", "identifier", "literal");
    test("lua", "local function run()", "run", "identifier", "function");
    test("rust", "println!(\"x\")", "println", "identifier", "macro");
    test("sql", "SELECT NULL", "NULL", "keyword", "literal");
    test("cpp", "// call()", "call", "comment", "comment");
    test("cpp", "\"run()\"", "run", "string", "string");
    Json rules = Json::object();
    Json global = Json::object();
    global["foreground"] = "#123456";
    global["fontSize"] = 15;
    syn::setRule(rules, "", "*", "keyword", "", global);
    Json specific = Json::object();
    specific["fontFamily"] = "Consolas";
    specific["fontWeight"] = 700;
    specific["italic"] = true;
    syn::setRule(rules, "", "python", "keyword", "", specific);
    Json themed = Json::object();
    themed["foreground"] = "#ABCDEF";
    themed["background"] = "#101010";
    themed["underline"] = true;
    syn::setRule(rules, "Nord Night", "python", "keyword", "", themed);
    Json exact = Json::object();
    exact["foreground"] = "#FEDCBA";
    syn::setRule(rules, "Nord Night", "python", "keyword", "return", exact);
    auto r = syn::resolve(rules, "Nord Night", "python", "keyword", "return");
    CHECK(r["foreground"].string() == "#FEDCBA" &&
          r["background"].string() == "#101010" &&
          r["fontSize"].integer() == 15 &&
          r["fontFamily"].string() == "Consolas" && r["italic"].boolean() &&
          r["fontWeight"].integer() == 700 && r["underline"].boolean());
    CHECK(syn::resolve(rules, "Nord Night", "java", "keyword")["foreground"]
              .string() == "#123456");
    Json invalid = Json::object();
    invalid["foreground"] = "wrong";
    invalid["fontSize"] = 100;
    invalid["fontWeight"] = 42;
    CHECK(syn::sanitize(invalid).asObject().empty());
    v2::CoreSettings c;
    c.syntaxRules = rules;
    c.save(p);
    auto d = v2::CoreSettings::load(p);
    CHECK(d.syntaxRules.dump() == rules.dump());
    {
      std::ofstream f(p);
      f << R"({"syntaxColors":{"keyword":"#AA1122"}})";
    }
    d = v2::CoreSettings::load(p);
    CHECK(syn::resolve(d.syntaxRules, "Nord Night", "cpp",
                       "keyword")["foreground"]
              .string() == "#AA1122");
    std::filesystem::remove(p);
    std::cout << ids.size() << " language profiles; "
              << syn::categories().size()
              << " categories; classification, inheritance, validation and "
                 "JSON roundtrip passed\n";
    return 0;
  } catch (const std::exception &e) {
    std::cerr << e.what() << '\n';
    return 1;
  }
}
