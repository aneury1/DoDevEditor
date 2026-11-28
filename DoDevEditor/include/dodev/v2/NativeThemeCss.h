#pragma once
#include <dodev/v2/Theme.h>

#include <string>
namespace dodev::v2 {
// This stylesheet is intentionally generated without wx or GTK dependencies.
// GTK's provider is installed only inside this process; all colors are derived
// from the selected application palette and composited before reaching GTK.
inline std::string gtkThemeCss(const Roles& roles) {
  const auto& window = roles.at("window.background");
  const auto& panel = roles.at("panel.background");
  const auto& control = roles.at("button.background");
  const auto& input = roles.at("input.background");
  const auto& selection = roles.at("selection.background");
  const auto text = theme::parse(roles.at("panel.foreground"), {0, 0, 0});
  auto readable = [&](const std::string& bg) {
    return hex(theme::readable(text, theme::parse(bg, {0, 0, 0})));
  };
  std::string css;
  auto rule = [&](const char* selector, const std::string& bg) {
    css += std::string(selector) + " { background-color: " + bg +
           "; color: " + readable(bg) +
           "; background-image: none; transition: none; box-shadow: none; "
           "border-color: " +
           control + "; }\n";
  };
  rule("window, dialog, headerbar, titlebar, .background", window);
  rule(
      "box, layout, fixed, eventbox, grid, paned, scrolledwindow, viewport, "
      "menubar, menu, menuitem, toolbar, statusbar, notebook, notebook > "
      "header, notebook > stack, frame, popover, scrollbar trough, separator, "
      "paned separator",
      panel);
  rule(
      "notebook > header tab, button, combobox button, spinbutton button, "
      "checkbutton, radiobutton, treeview header button, scrollbar slider, "
      "button.flat, checkbutton check, radiobutton radio",
      control);
  rule(
      "entry, spinbutton, textview, textview text, treeview, list, list row, "
      "scrolledwindow viewport, combobox, combobox entry, searchentry, view, "
      "notebook > header tab:checked",
      input);
  rule(
      "menuitem:hover, button:hover, notebook > header tab:hover, "
      "treeview:selected, treeview:selected:focus, list row:selected, "
      "row:selected, textview text selection, entry selection, checkbutton "
      "check:checked, radiobutton radio:checked",
      selection);
  // Native GTK labels can otherwise retain the system foreground instead of
  // inheriting the semantic color of their selected/hovered parent.
  css +=
      "label { color: inherit; }\nmenuitem:hover label, button:hover label, "
      "row:selected label { color: " +
      readable(selection) + "; }\n";
  return css;
}
}  // namespace dodev::v2
