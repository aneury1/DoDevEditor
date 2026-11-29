#include <dodev/v2/NativeThemeCss.h>
#include <iostream>
#include <string>
using namespace dodev::v2;
int main(int argc, char **argv) {
  if (argc == 2 && std::string(argv[1]) == "--list") {
    for (const auto &palette : palettes)
      std::cout << palette.name << '\n';
    return 0;
  }
  for (const auto &palette : palettes) {
    auto roles = makeRoles(palette);
    auto css = gtkThemeCss(roles);
    if (argc == 2 && std::string(argv[1]) == palette.name) {
      std::cout << css;
      return 0;
    }
    for (const auto *role : {"window", "panel", "input", "button", "table",
                             "selection", "tab.active", "tab.inactive"}) {
      auto bg = roles.at(std::string(role) + ".background"),
           fg = roles.at(std::string(role) + ".foreground");
      if (dodev::theme::contrast(dodev::theme::parse(bg, {0, 0, 0}),
                                 dodev::theme::parse(fg, {0, 0, 0})) < 4.5)
        return 1;
    }
    for (const auto *selector : {"layout, fixed, eventbox", "notebook > stack",
                                 "scrolledwindow viewport", "paned separator",
                                 "treeview header button",
                                 "textview text selection", "entry selection"})
      if (css.find(selector) == std::string::npos)
        return 2;
    for (const auto *role : {"window", "panel", "input", "button", "selection"})
      if (css.find("background-color: " +
                   roles.at(std::string(role) + ".background")) ==
          std::string::npos)
        return 3;
  }
  if (argc == 2)
    return 4;
  std::cout << "All built-in palettes have readable semantic pairs and native "
               "container CSS.\n";
  return 0;
}
