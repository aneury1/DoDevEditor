#include "WxV2Theme.h"
#include <iostream>
#include <map>
#include <memory>
#include <wx/dcmemory.h>
#include <wx/image.h>
using namespace dodev::v2;
class ThemeTestApp : public wxApp {
public:
  bool OnInit() override { return true; }
};
wxIMPLEMENT_APP_NO_MAIN(ThemeTestApp);
static wxColour c(const Roles &roles, const char *key) {
  return wxColour(wxString::FromUTF8(roles.at(key).c_str()));
}
static bool pixel(wxBitmap &bitmap, const wxColour &expected) {
  auto image = bitmap.ConvertToImage();
  return image.IsOk() && image.GetRed(12, 12) == expected.Red() &&
         image.GetGreen(12, 12) == expected.Green() &&
         image.GetBlue(12, 12) == expected.Blue();
}
static bool painted(wxAuiDockArt &art, wxWindow *window,
                    const wxColour &expected, bool sash = false) {
  wxBitmap bitmap(32, 32, 24);
  {
    wxMemoryDC dc(bitmap);
    dc.SetBackground(*wxWHITE_BRUSH);
    dc.Clear();
    if (sash)
      art.DrawSash(dc, window, wxVERTICAL, wxRect(0, 0, 32, 32));
    else
      art.DrawBackground(dc, window, wxVERTICAL, wxRect(0, 0, 32, 32));
    dc.SelectObject(wxNullBitmap);
  }
  return pixel(bitmap, expected);
}
static bool tabPainted(wxAuiTabArt &art, wxWindow *window,
                       const wxColour &expected) {
  wxBitmap bitmap(32, 32, 24);
  {
    wxMemoryDC dc(bitmap);
    dc.SetBackground(*wxWHITE_BRUSH);
    dc.Clear();
    art.DrawBackground(dc, window, wxRect(0, 0, 32, 32));
    dc.SelectObject(wxNullBitmap);
  }
  return pixel(bitmap, expected);
}
static int verify() {
  auto *frame = new wxFrame(nullptr, wxID_ANY, "Theme test", wxDefaultPosition,
                            wxSize(640, 480));
  auto *workspace = new V2Tabs(frame, false, true);
  auto *output = new V2Tabs(frame);
  auto *editor = new V2Tabs(frame);
  wxAuiManager mgr(frame);
  mgr.AddPane(
      workspace,
      wxAuiPaneInfo().Name("workspace").Left().BestSize(200, 300).Floatable());
  mgr.AddPane(
      output,
      wxAuiPaneInfo().Name("output").Bottom().BestSize(300, 120).Floatable());
  mgr.AddPane(editor, wxAuiPaneInfo().Name("editor").CenterPane());
  mgr.Update();
  const long closeFlags = wxAUI_NB_CLOSE_BUTTON | wxAUI_NB_CLOSE_ON_ACTIVE_TAB |
                          wxAUI_NB_CLOSE_ON_ALL_TABS |
                          wxAUI_NB_MIDDLE_CLICK_CLOSE;
  int result = 0;
  if ((workspace->GetWindowStyleFlag() & closeFlags) ||
      !(workspace->GetWindowStyleFlag() & wxAUI_NB_TAB_MOVE) ||
      !(editor->GetWindowStyleFlag() & wxAUI_NB_CLOSE_ON_ALL_TABS) ||
      !(output->GetWindowStyleFlag() & wxAUI_NB_CLOSE_ON_ALL_TABS))
    result = 8;
  for (auto *book : {workspace, output, editor}) {
    book->AddPage(new wxPanel(book), "One");
    book->AddPage(new wxPanel(book), "Two", true);
  }
  std::map<V2Tabs *, wxAuiTabArt *> originalArt;
  std::map<V2Tabs *, wxWindow *> selectedPages;
  for (auto *book : {workspace, output, editor})
    selectedPages[book] = book->GetCurrentPage();
  frame->Show();
  for (auto &palette : palettes) {
    if (result)
      break;
    auto roles = makeRoles(palette);
    auto panel = c(roles, "panel.background"),
         active = c(roles, "tab.active.background"),
         control = c(roles, "button.background"),
         text = c(roles, "panel.foreground"), accent = c(roles, "accent"),
         window = c(roles, "window.background");
#if defined(DODEV_GTK3_THEME) && defined(__WXGTK__) && !defined(_WIN32)
    if (!nativePalette(roles)) {
      result = 1;
      break;
    }
#else
    // wxMSW and other non-GTK ports use the portable AUI painting path.
    if (nativePalette(roles)) {
      result = 11;
      break;
    }
#endif
    applyDockArt(mgr, window, panel, control, text);
    if (!painted(*mgr.GetArtProvider(), frame, window) ||
        !painted(*mgr.GetArtProvider(), frame, control, true)) {
      result = 2;
      break;
    }
    std::unique_ptr<wxAuiDockArt> floatingArt(mgr.GetArtProvider()->Clone());
    floatingArt->UpdateColoursFromSystem();
    if (!dynamic_cast<V2DockArt *>(floatingArt.get()) ||
        !painted(*floatingArt, frame, window)) {
      result = 3;
      break;
    }
    for (auto *book : {workspace, output, editor}) {
      book->applyPalette(palette.name, panel, active, text, control, accent);
      if (book->GetPageCount() != 2 || book->GetSelection() != 1 ||
          book->GetCurrentPage() != selectedPages.at(book)) {
        result = 9;
        break;
      }
      if (originalArt.count(book) &&
          originalArt[book] != book->GetArtProvider()) {
        result = 10;
        break;
      }
      originalArt[book] = book->GetArtProvider();
      auto *art = book->GetAuiManager().GetArtProvider();
      art->UpdateColoursFromSystem();
      if (!dynamic_cast<V2DockArt *>(art) || !painted(*art, book, panel) ||
          !painted(*art, book, control, true) ||
          !tabPainted(*book->GetArtProvider(), book, panel)) {
        result = 4;
        break;
      }
      book->GetArtProvider()->UpdateColoursFromSystem();
      if (!tabPainted(*book->GetArtProvider(), book, panel)) {
        result = 5;
        break;
      }
    }
    if (result)
      break;
  }
  if (!result) {
    // Exercise an actual detached notebook and its independently owned manager.
    frame->Show();
    mgr.GetPane("workspace").Float().FloatingSize(280, 300).Show();
    mgr.Update();
    auto &pane = mgr.GetPane("workspace");
    auto *floating = pane.frame;
    auto *floatingManager =
        floating ? wxAuiManager::GetManager(floating) : nullptr;
    if (!floatingManager || floatingManager->GetManagedWindow() != floating ||
        !dynamic_cast<V2DockArt *>(floatingManager->GetArtProvider()))
      result = 6;
    else {
      auto roles = makeRoles(palettes[0]);
      auto bg = c(roles, "panel.background"),
           ctrl = c(roles, "button.background"),
           fg = c(roles, "panel.foreground");
      applyDockArt(*floatingManager, bg, bg, ctrl, fg);
      if (!painted(*floatingManager->GetArtProvider(), floating, bg))
        result = 7;
    }
    mgr.GetPane("workspace").Dock().Left().Show();
    mgr.Update();
  }
  mgr.UnInit();
  delete frame;
  return result;
}
int main(int argc, char **argv) {
  if (!wxEntryStart(argc, argv))
    return 1;
  if (!wxTheApp->CallOnInit()) {
    wxEntryCleanup();
    return 1;
  }
  int result = verify();
  wxTheApp->OnExit();
  wxEntryCleanup();
  if (result)
    std::cerr << "Native theme regression failed: " << result << '\n';
  return result;
}
