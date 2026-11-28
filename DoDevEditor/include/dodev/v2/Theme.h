#pragma once
#include <dodev/themes/ThemeContrast.h>

#include <array>
#include <cstdio>
#include <map>
#include <string>
#include <vector>
namespace dodev::v2 {
struct Palette {
  const char* name;
  const char* window;
  const char* panel;
  const char* input;
  const char* control;
  const char* text;
  const char* accent;
  const char* keyword;
  const char* string;
  const char* comment;
};
inline constexpr Palette palettes[] = {
    {"Midnight", "#0C1020", "#131B2E", "#0F1930", "#202D46", "#E7F0FF",
     "#579AFF", "#81A8FF", "#96D8A3", "#7890AC"},
    {"Graphite", "#141518", "#1D1E23", "#191A1F", "#2B2D32", "#E8E8EC",
     "#B9B9C9", "#A3B8E8", "#B5CC97", "#8E939D"},
    {"Aurora", "#091B21", "#10282D", "#0A2227", "#173D41", "#E0FFF6", "#33D5BD",
     "#76E1CE", "#FFD484", "#76A3A4"},
    {"Amethyst", "#15101F", "#221B31", "#1A1527", "#342A49", "#F2EDFF",
     "#BD93F9", "#D7ABFF", "#91E3C9", "#9C8CAF"},
    {"Paper", "#F7F8FB", "#FFFFFF", "#FFFFFF", "#EAEFF6", "#263249", "#3768D0",
     "#3C65B6", "#13815F", "#748399"},
    {"Glass Studio", "#0C1025", "#1A2342C8", "#111B34D8", "#38476EAF",
     "#EFF3FF", "#7E9DFF", "#A8B6FF", "#8EE4BF", "#93A2C5"},
    {"Glass Spotify", "#080D0B", "#15221BC4", "#0D2115E2", "#274A36B0",
     "#F0FFF3", "#1ED760", "#79F5A0", "#A6E6C0", "#78A18A"},
    {"Music Nocturne", "#060609", "#111117", "#1C1C25", "#FFFFFF12", "#F4F4F8",
     "#B79CFF", "#B7A5FF", "#9FDDB5", "#808094"},
    {"Music Aurora Glass", "#080912", "#161A29CC", "#080912", "#FFFFFF1A",
     "#F7F7FB", "#7DD3FC", "#A1D8FF", "#ACF2D8", "#9BA7C5"},
    {"Music Daylight", "#F3F1EC", "#FFFFFF", "#F3F1EC", "#0000000D", "#16161D",
     "#7C3AED", "#6E39AE", "#176B55", "#84848F"},
    {"Copper", "#1D1512", "#2B211B", "#251B17", "#48372B", "#FFF1DB", "#ED9B62",
     "#F3B777", "#C4DEA1", "#AC937C"},
    {"VS Code Dark Modern", "#181818", "#1F1F1F", "#252526", "#2D2D30",
     "#D4D4D4", "#007ACC", "#569CD6", "#CE9178", "#6A9955"},
    {"VS Code Light Modern", "#F3F3F3", "#FFFFFF", "#FFFFFF", "#EDEDED",
     "#333333", "#007ACC", "#0000FF", "#A31515", "#008000"},
    {"Nord Night", "#242933", "#2E3440", "#2B303B", "#3B4252", "#ECEFF4",
     "#88C0D0", "#81A1C1", "#A3BE8C", "#9DA9BD"},
    {"Dracula Night", "#191A21", "#21222C", "#282A36", "#363849", "#F8F8F2",
     "#BD93F9", "#FF79C6", "#F1FA8C", "#A0AECF"},
    {"Monokai Classic", "#1D1E19", "#272822", "#272822", "#383830", "#F8F8F2",
     "#A6E22E", "#F92672", "#E6DB74", "#AAA99A"},
    {"Tokyo Night", "#16161E", "#1F2335", "#1A1B26", "#292E42", "#C0CAF5",
     "#7AA2F7", "#7AA2F7", "#9ECE6A", "#8996B8"},
    {"One Dark", "#21252B", "#282C34", "#282C34", "#353B45", "#ABB2BF",
     "#61AFEF", "#C678DD", "#98C379", "#8D98A8"},
    {"Forest Night", "#101A15", "#18271F", "#142119", "#294135", "#E2F3E8",
     "#6CCB93", "#86D9AC", "#E1C58B", "#9BB4A4"},
    {"Ocean Deep", "#071622", "#102536", "#0B1D2A", "#1B3649", "#DEF2FF",
     "#48BCE5", "#7CC8FF", "#8BE0CE", "#8FAEC4"},
    {"Solarized Light", "#FDF6E3", "#EEE8D5", "#FDF6E3", "#E4DCC7", "#394B52",
     "#268BD2", "#125E91", "#436B18", "#586E75"},
    {"GitHub Light", "#F6F8FA", "#FFFFFF", "#FFFFFF", "#EAEFF4", "#24292F",
     "#0969DA", "#8250DF", "#0A3069", "#57606A"},
    {"Lavender Light", "#F3F0FA", "#F9F7FF", "#FFFFFF", "#E6DFF5", "#342B49",
     "#7653C6", "#6441A8", "#23694A", "#665C78"},
    {"Sandstone", "#F6F0E7", "#FCF8F1", "#FFFCF6", "#E9DDCE", "#40352C",
     "#9B5B27", "#8C451B", "#38652D", "#695B4C"},
    {"High Contrast", "#000000", "#111111", "#000000", "#222222", "#FFFFFF",
     "#FFD700", "#80DFFF", "#B8FF80", "#C0C0C0"},
    {"Abyss Blue", "#101827", "#192536", "#111D2D", "#243751", "#E1ECFF",
     "#78B5FF", "#9DBDFF", "#A6E5CB", "#9CADC8"},
    {"Ivory Studio", "#F5F2EA", "#FDFBF6", "#FFFFFF", "#E7DFD0", "#322C24",
     "#975A25", "#76421F", "#286146", "#625B50"},
    {"Rosewood", "#22171B", "#302026", "#281A20", "#432D35", "#F8E7EB",
     "#F0A5B5", "#F4B2C7", "#D3E5A4", "#D1A9B2"},
};
using Roles = std::map<std::string, std::string>;
inline std::string hex(theme::RGB c) {
  char s[8];
  std::snprintf(s, sizeof(s), "#%02X%02X%02X", unsigned(c.r), unsigned(c.g),
                unsigned(c.b));
  return s;
}
inline Roles makeRoles(const Palette& p) {
  using namespace dodev::theme;
  auto window = parse(p.window, {0, 0, 0});
  auto panel = parse(p.panel, window);
  auto input = parse(p.input, panel);
  auto control = parse(p.control, panel);
  auto text = parse(p.text, window);
  auto accent = parse(p.accent, window);
  auto selected = mix(input, accent, 0.3);
  Roles roles;
  auto pair = [&](const std::string& n, RGB b) {
    roles[n + ".background"] = hex(b);
    roles[n + ".foreground"] = hex(readable(text, b));
  };
  pair("window", window);
  pair("panel", panel);
  pair("editor", input);
  pair("input", input);
  pair("button", control);
  pair("table", input);
  pair("table.header", control);
  pair("terminal", input);
  pair("tab.active", input);
  pair("tab.inactive", panel);
  pair("selection", selected);
  roles["accent"] = hex(readable(accent, panel));
  roles["editor.caret"] = hex(readable(text, input));
  roles["editor.lineNumber"] = hex(readable(mix(text, input, .2), panel));
  roles["syntax.keyword"] = hex(readable(parse(p.keyword, input), input));
  roles["syntax.string"] = hex(readable(parse(p.string, input), input));
  roles["syntax.comment"] = hex(readable(parse(p.comment, input), input));
  return roles;
}
}  // namespace dodev::v2
