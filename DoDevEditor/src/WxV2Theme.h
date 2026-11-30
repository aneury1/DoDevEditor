#pragma once
#include <algorithm>
#include <dodev/themes/ThemeContrast.h>
#include <dodev/v2/NativeThemeCss.h>
#include <memory>
#include <string>
#include <wx/aui/aui.h>
#include <wx/dc.h>
#include <wx/wx.h>
#if defined(DODEV_GTK3_THEME) && defined(__WXGTK__) && !defined(_WIN32)
#include <gtk/gtk.h>
#endif
namespace dodev::v2 {
inline wxColour readableWx(const wxColour &f, const wxColour &b) {
  auto c = theme::readable({f.Red(), f.Green(), f.Blue()},
                           {b.Red(), b.Green(), b.Blue()});
  return wxColour(c.r, c.g, c.b);
}
// The native AUI art can ignore SetBackgroundColour and derive gray gradients
// from system colors. Keep its geometry/hit testing, replace the actual
// painting.
class V2TabArt final : public wxAuiGenericTabArt {
  struct Palette {
    wxColour panel, active, text, accent;
    unsigned long revision = 0;
  };
  std::shared_ptr<Palette> palette_;
  unsigned long appliedRevision_ = 0;
  void syncPalette() {
    if (appliedRevision_ != palette_->revision) {
      SetColour(palette_->panel);
      SetActiveColour(palette_->active);
      appliedRevision_ = palette_->revision;
    }
  }

public:
  V2TabArt(wxColour panel, wxColour active, wxColour text, wxColour accent)
      : palette_(
            std::make_shared<Palette>(Palette{panel, active, text, accent})) {
    SetColour(panel);
    SetActiveColour(active);
  }
  void setPalette(const wxColour &panel, const wxColour &active,
                  const wxColour &text, const wxColour &accent) {
    *palette_ = {panel, active, text, accent, palette_->revision + 1};
    syncPalette();
  }
  wxAuiTabArt *Clone() override { return new V2TabArt(*this); }
  void UpdateColoursFromSystem() override {
    wxAuiGenericTabArt::UpdateColoursFromSystem();
    SetColour(palette_->panel);
    SetActiveColour(palette_->active);
  }
  void DrawBorder(wxDC &dc, wxWindow *, const wxRect &rect) override {
    dc.SetPen(wxPen(palette_->panel));
    dc.SetBrush(*wxTRANSPARENT_BRUSH);
    dc.DrawRectangle(rect);
  }
  void DrawButton(wxDC &dc, wxWindow *wnd, const wxRect &rect, int id,
                  int state, int orientation, wxRect *out) override {
    syncPalette();
    wxRect button;
    wxAuiGenericTabArt::DrawButton(dc, wnd, rect, id, state, orientation,
                                   &button);
    if (out)
      *out = button;
    if ((state & wxAUI_BUTTON_STATE_HIDDEN) || button.IsEmpty())
      return;
    wxDCClipper clip(dc, button);
    auto bg = (state & (wxAUI_BUTTON_STATE_HOVER | wxAUI_BUTTON_STATE_PRESSED))
                  ? palette_->active
                  : palette_->panel;
    auto fg = readableWx(palette_->text, bg);
    dc.SetPen(*wxTRANSPARENT_PEN);
    dc.SetBrush(wxBrush(bg));
    dc.DrawRectangle(button);
    const int x = button.x + button.width / 2, y = button.y + button.height / 2,
              d = std::max(2, wnd->FromDIP(3));
    dc.SetPen(wxPen(fg));
    if (id == wxAUI_BUTTON_LEFT) {
      dc.DrawLine(x + d, y - d, x - d, y);
      dc.DrawLine(x - d, y, x + d, y + d + 1);
    } else if (id == wxAUI_BUTTON_RIGHT) {
      dc.DrawLine(x - d, y - d, x + d, y);
      dc.DrawLine(x + d, y, x - d, y + d + 1);
    } else if (id == wxAUI_BUTTON_CLOSE) {
      dc.DrawLine(x - d, y - d, x + d + 1, y + d + 1);
      dc.DrawLine(x + d, y - d, x - d - 1, y + d + 1);
    } else {
      dc.DrawLine(x - d, y - 1, x, y + d);
      dc.DrawLine(x, y + d, x + d + 1, y - 1);
    }
  }
  void DrawBackground(wxDC &dc, wxWindow *, const wxRect &rect) override {
    dc.SetPen(*wxTRANSPARENT_PEN);
    dc.SetBrush(wxBrush(palette_->panel));
    dc.DrawRectangle(rect);
  }
  void DrawTab(wxDC &dc, wxWindow *wnd, const wxAuiNotebookPage &page,
               const wxRect &rect, int state, wxRect *tab, wxRect *button,
               int *extent) override {
    syncPalette();
    wxRect t, b;
    wxAuiGenericTabArt::DrawTab(dc, wnd, page, rect, state, &t, &b, extent);
    if (tab)
      *tab = t;
    if (button)
      *button = b;
    auto area = t;
    area.Intersect(rect);
    if (area.width <= 4 || area.height <= 4)
      return;
    wxDCClipper clip(dc, area);
    auto bg = page.active ? palette_->active : palette_->panel;
    auto fg = readableWx(palette_->text, bg);
    dc.SetPen(*wxTRANSPARENT_PEN);
    dc.SetBrush(wxBrush(bg));
    dc.DrawRectangle(area);
    dc.SetPen(wxPen(page.active ? palette_->accent : palette_->panel,
                    page.active ? 2 : 1));
    dc.DrawLine(t.x, t.y + 1, t.GetRight() + 1, t.y + 1);
    dc.SetFont(page.active ? m_selectedFont : m_normalFont);
    dc.SetTextForeground(fg);
    int x = t.x + wnd->FromDIP(8), right = t.GetRight() - wnd->FromDIP(7);
    if (page.bitmap.IsOk()) {
      auto bmp = page.bitmap.GetBitmapFor(wnd);
      dc.DrawBitmap(bmp, x, t.y + (t.height - bmp.GetHeight()) / 2, true);
      x += bmp.GetWidth() + wnd->FromDIP(4);
    }
    if (!(state & wxAUI_BUTTON_STATE_HIDDEN) && b.width > 0) {
      right = std::min(right, b.x - 3);
      auto cx = b.x + b.width / 2, cy = b.y + b.height / 2;
      auto d = wnd->FromDIP(3);
      dc.SetPen(wxPen(fg, 1));
      dc.DrawLine(cx - d, cy - d, cx + d + 1, cy + d + 1);
      dc.DrawLine(cx + d, cy - d, cx - d - 1, cy + d + 1);
    }
    auto label = page.caption;
    while (!label.empty() && dc.GetTextExtent(label).x > right - x)
      label.RemoveLast();
    if (label != page.caption) {
      while (!label.empty() && dc.GetTextExtent(label + "...").x > right - x)
        label.RemoveLast();
      if (right - x >= dc.GetTextExtent("...").x)
        label += "...";
    }
    if (right > x)
      dc.DrawText(label, x, t.y + (t.height - dc.GetCharHeight()) / 2);
  }
};
// AUI managers own their art providers. Floating frames clone them, so the
// clone must preserve our subclass and not fall back to default system art.
class V2DockArt final : public wxAuiDefaultDockArt {
public:
  wxAuiDockArt *Clone() override { return new V2DockArt(*this); }
  void UpdateColoursFromSystem() override {
  } // selected application theme is authoritative
  void DrawSash(wxDC &dc, wxWindow *, int, const wxRect &rect) override {
    dc.SetPen(*wxTRANSPARENT_PEN);
    dc.SetBrush(wxBrush(GetColour(wxAUI_DOCKART_SASH_COLOUR)));
    dc.DrawRectangle(rect);
  }
  void DrawBackground(wxDC &dc, wxWindow *, int, const wxRect &rect) override {
    dc.SetPen(*wxTRANSPARENT_PEN);
    dc.SetBrush(wxBrush(GetColour(wxAUI_DOCKART_BACKGROUND_COLOUR)));
    dc.DrawRectangle(rect);
  }
  void DrawBorder(wxDC &dc, wxWindow *, const wxRect &rect,
                  wxAuiPaneInfo &) override {
    dc.SetPen(wxPen(GetColour(wxAUI_DOCKART_BORDER_COLOUR)));
    dc.SetBrush(*wxTRANSPARENT_BRUSH);
    auto r = rect;
    for (int i = 0; i < GetMetric(wxAUI_DOCKART_PANE_BORDER_SIZE) &&
                    r.width > 0 && r.height > 0;
         ++i) {
      dc.DrawRectangle(r);
      r.Deflate(1);
    }
  }
};
inline void applyDockArt(wxAuiManager &mgr, const wxColour &window,
                         const wxColour &panel, const wxColour &control,
                         const wxColour &text) {
  if (!dynamic_cast<V2DockArt *>(mgr.GetArtProvider()))
    mgr.SetArtProvider(new V2DockArt);
  auto *a = mgr.GetArtProvider();
  auto set = [&](int role, const wxColour &c) {
    if (a->GetColour(role) != c)
      a->SetColour(role, c);
  };
  set(wxAUI_DOCKART_BACKGROUND_COLOUR, window);
  set(wxAUI_DOCKART_SASH_COLOUR, control);
  set(wxAUI_DOCKART_BORDER_COLOUR, control);
  set(wxAUI_DOCKART_GRIPPER_COLOUR, control);
  set(wxAUI_DOCKART_ACTIVE_CAPTION_COLOUR, control);
  set(wxAUI_DOCKART_ACTIVE_CAPTION_GRADIENT_COLOUR, control);
  set(wxAUI_DOCKART_ACTIVE_CAPTION_TEXT_COLOUR, readableWx(text, control));
  set(wxAUI_DOCKART_INACTIVE_CAPTION_COLOUR, panel);
  set(wxAUI_DOCKART_INACTIVE_CAPTION_GRADIENT_COLOUR, panel);
  set(wxAUI_DOCKART_INACTIVE_CAPTION_TEXT_COLOUR, readableWx(text, panel));
  a->SetMetric(wxAUI_DOCKART_GRADIENT_TYPE, wxAUI_GRADIENT_NONE);
}
// wxAuiNotebook has its OWN manager, separate from the outer frame manager.
// This art paints the empty page area, spaces around tabs and internal sashes.
class V2Tabs : public wxAuiNotebook {
  std::string paletteName_;

public:
  explicit V2Tabs(wxWindow *p, bool closable = true, bool movable = false)
      : wxAuiNotebook(p, wxID_ANY, wxDefaultPosition, wxDefaultSize,
                      wxAUI_NB_TOP | wxAUI_NB_SCROLL_BUTTONS |
                          ((closable || movable) ? wxAUI_NB_TAB_MOVE : 0) |
                          (closable ? wxAUI_NB_CLOSE_ON_ALL_TABS : 0)) {}
  int FindTab(wxWindow *page) const { return GetPageIndex(page); }
  void applyPalette(const std::string &name, const wxColour &panel,
                    const wxColour &active, const wxColour &text,
                    const wxColour &control, const wxColour &accent) {
    if (GetBackgroundColour() != panel)
      SetBackgroundColour(panel);
    auto foreground = readableWx(text, panel);
    if (GetForegroundColour() != foreground)
      SetForegroundColour(foreground);
    applyDockArt(m_mgr, panel, panel, control, text);
    if (auto *art = dynamic_cast<V2TabArt *>(GetArtProvider())) {
      if (paletteName_ != name)
        art->setPalette(panel, active, text, accent);
    } else
      SetArtProvider(new V2TabArt(panel, active, text, accent));
    paletteName_ = name;
    for (auto *child : GetChildren())
      if (auto *tabs = dynamic_cast<wxAuiTabCtrl *>(child))
        tabs->Refresh(false);
    Refresh(false);
  }
};
inline bool nativePalette(const Roles &roles) {
#if defined(DODEV_GTK3_THEME) && defined(__WXGTK__) && !defined(_WIN32)
  auto *screen = gdk_screen_get_default();
  if (!screen)
    return false;
  auto css = gtkThemeCss(roles);
  // Install only successfully parsed CSS. A failed parse must not discard the
  // previously active native palette. The provider is local to this process.
  auto *next = gtk_css_provider_new();
  GError *error = nullptr;
  const bool ok = gtk_css_provider_load_from_data(
      next, css.data(), static_cast<gssize>(css.size()), &error);
  if (!ok || error) {
    if (error) {
      wxLogWarning("GTK theme CSS: %s", wxString::FromUTF8(error->message));
      g_error_free(error);
    }
    g_object_unref(next);
    return false;
  }
  static GtkCssProvider *provider = nullptr;
  gtk_style_context_add_provider_for_screen(
      screen, GTK_STYLE_PROVIDER(next), GTK_STYLE_PROVIDER_PRIORITY_USER + 1);
  if (provider) {
    gtk_style_context_remove_provider_for_screen(screen,
                                                 GTK_STYLE_PROVIDER(provider));
    g_object_unref(provider);
  }
  provider = next;
  return true;
#else
  (void)roles;
  return false;
#endif
}
} // namespace dodev::v2
