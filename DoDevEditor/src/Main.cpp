#include <dodev/v2/StartupPath.h>
#include <dodev/v2/Utf8Path.h>
// Native frontend for the V2 host. No plugin-specific includes or linkage.
#include "WxSyntaxSettings.h"
#include "WxTerminal.h"
#include "WxV2Theme.h"
#include <algorithm>
#include <cctype>
#include <chrono>
#include <dodev/sdk/TableData.h>
#include <dodev/v2/BackgroundResult.h>
#include <dodev/v2/CoreSettings.h>
#include <dodev/v2/Discovery.h>
#include <dodev/v2/FileOperations.h>
#include <dodev/v2/Host.h>
#include <dodev/v2/PluginPreferences.h>
#include <dodev/v2/PngExport.h>
#include <dodev/v2/SlowOperation.h>
#include <dodev/v2/ViewDiff.h>
#include <dodev/v2/WorkspaceFiles.h>
#include <dodev/v2/WorkspaceSearch.h>
#include <fstream>
#include <functional>
#include <map>
#include <set>
#include <wx/accel.h>
#include <wx/aui/aui.h>
#include <wx/checklst.h>
#include <wx/choicdlg.h>
#include <wx/clipbrd.h>
#include <wx/clrpicker.h>
#include <wx/dataobj.h>
#include <wx/dirdlg.h>
#include <wx/eventfilter.h>
#include <wx/filedlg.h>
#include <wx/html/htmlwin.h>
#include <wx/image.h>
#include <wx/listctrl.h>
#include <wx/mstream.h>
#include <wx/notebook.h>
#include <wx/scrolwin.h>
#include <wx/spinctrl.h>
#include <wx/stc/stc.h>
#include <wx/stdpaths.h>
#include <wx/timer.h>
#include <wx/treectrl.h>
#include <wx/weakref.h>
#include <wx/wx.h>
using namespace dodev::v2;
namespace {
wxString W(const std::string &s) {
  return wxString::FromUTF8(s.data(), s.size());
}
std::string S(const wxString &s) {
  auto a = s.ToUTF8();
  return a.data() ? std::string(a.data(), a.length()) : std::string();
}
wxString P(const fs::path &p) { return W(pathToUtf8(p)); }
fs::path F(const wxString &p) { return pathFromUtf8(S(p)); }
class StaticHtml final : public wxHtmlWindow {
  wxString source_, lastBackground_, lastForeground_;

public:
  explicit StaticHtml(wxWindow *p) : wxHtmlWindow(p, wxID_ANY) {
    Bind(wxEVT_HTML_LINK_CLICKED, [](wxHtmlLinkEvent &) {});
  }
  void content(const wxString &html) { source_ = html; }
  void palette(const wxColour &bg, const wxColour &fg) {
    auto b = bg.GetAsString(wxC2S_HTML_SYNTAX),
         f = fg.GetAsString(wxC2S_HTML_SYNTAX);
    if (b == lastBackground_ && f == lastForeground_)
      return;
    lastBackground_ = b;
    lastForeground_ = f;
    auto html = source_;
    auto lower = html.Lower();
    auto start = lower.Find("<body");
    auto body = wxString("<body bgcolor=\"") + b + "\" text=\"" + f + "\">";
    if (start != wxNOT_FOUND) {
      auto rest = html.Mid(start);
      auto end = rest.Find('>');
      if (end != wxNOT_FOUND)
        html = html.Left(start) + body + rest.Mid(end + 1);
    } else
      html = "<html>" + body + html + "</body></html>";
    SetPage(html);
    SetBackgroundColour(bg);
    SetForegroundColour(fg);
  }

protected:
  wxHtmlOpeningStatus OnOpeningURL(wxHtmlURLType, const wxString &,
                                   wxString *) const override {
    return wxHTML_BLOCK;
  }
};
class TerminalPane : public wxPanel {
public:
  std::shared_ptr<dodev::AsyncTerminal> transport =
      std::make_shared<dodev::AsyncTerminal>();
  dodev::AsyncTerminal &session = *transport;
  dodev::TerminalScreen screen;
  WxTerminal *widget = nullptr;
  fs::path cwd;
  std::string shell;
  TerminalProfile profile;
  bool startingMessage = false;
  std::chrono::steady_clock::time_point requested;
  TerminalPane(wxWindow *parent, fs::path dir, const CoreSettings &c,
               TerminalProfile p)
      : wxPanel(parent), cwd(std::move(dir)), shell(c.shell),
        profile(std::move(p)) {
    screen.setScrollbackLimit(c.scrollback);
    widget = new WxTerminal(this, session, screen, [this] { return start(); });
    auto *s = new wxBoxSizer(wxVERTICAL);
    auto *bar = new wxBoxSizer(wxHORIZONTAL);
    bar->Add(new wxStaticText(this, wxID_ANY, W(profile.name)), 1,
             wxALIGN_CENTER_VERTICAL | wxALL, 4);
    auto *copy = new wxButton(this, wxID_ANY, "Copy");
    auto *exportBtn = new wxButton(this, wxID_ANY, "Export Output...");
    bar->Add(copy, 0, wxALL, 2);
    bar->Add(exportBtn, 0, wxALL, 2);
    s->Add(bar, 0, wxEXPAND);
    s->Add(widget, 1, wxEXPAND);
    SetSizer(s);
    copy->Bind(wxEVT_BUTTON, [this](wxCommandEvent &) { widget->copy(); });
    exportBtn->Bind(wxEVT_BUTTON, [this](wxCommandEvent &) {
      try {
        exportOutput();
      } catch (const std::exception &e) {
        wxMessageBox(W(e.what()), "Export", wxOK | wxICON_ERROR, this);
      }
    });
  }
  bool start() {
    if (session.running())
      return true;
    screen.resetSession();
    startingMessage = true;
    requested = std::chrono::steady_clock::now();
    screen.feed("Starting " + profile.name + "...\r\n");
    widget->Refresh();
    return session.start(cwd, shell, profile.argv);
  }
  void restart() {
    if (session.starting())
      return;
    screen.resetSession();
    startingMessage = true;
    requested = std::chrono::steady_clock::now();
    screen.feed("Restarting terminal...\r\n");
    session.restart(cwd, shell, profile.argv);
    widget->resizeTerminal();
    widget->Refresh();
  }
  void poll() {
    if (session.starting())
      return;
    auto out = session.takeOutput(32768);
    if (!out.empty()) {
      if (startingMessage) {
        startingMessage = false;
        SlowOperation::record(F(wxGetHomeDir()) / ".dodev" / "performance.log",
                              "terminal.first-output",
                              std::chrono::steady_clock::now() - requested);
        screen.resetSession();
      }
      screen.feed(out);
      widget->Refresh();
    }
  }
  void exportOutput() {
    poll();
    wxFileDialog d(this, "Export terminal output", wxEmptyString,
                   "terminal.txt", "Text files (*.txt)|*.txt|All files|*",
                   wxFD_SAVE | wxFD_OVERWRITE_PROMPT);
    if (d.ShowModal() != wxID_OK)
      return;
    screen.exportText(F(d.GetPath()));
  }
};
// AUI books provide native close buttons and retain page identity when
// reordered.
using Tabs = V2Tabs;
class Frame : public wxFrame, public wxEventFilter {
  fs::path home_ = F(wxGetHomeDir()) / ".dodev";
  Host host_{home_};
  CoreSettings config_;
  wxTimer timer_{this};
  std::vector<TerminalPane *> terminals_;
  std::vector<std::shared_ptr<dodev::AsyncTerminal>> retiredTerminals_;
  std::shared_ptr<BackgroundResult<SearchResult>> searchJob_;
  std::shared_ptr<BackgroundResult<FileIndex>> indexJob_;
  fs::path indexRoot_;
  bool filterInstalled_ = false, closing_ = false, applyingTheme_ = false;
  std::string nativeThemeName_;
  bool themeQueued_ = false, fullThemeQueued_ = false;
  std::vector<wxWeakRef<wxWindow>> pendingThemeWindows_;
  void queueTheme(wxWindow *w, bool full = false) {
    if (closing_)
      return;
    if (full)
      fullThemeQueued_ = true;
    else if (w)
      pendingThemeWindows_.emplace_back(w);
    if (themeQueued_)
      return;
    themeQueued_ = true;
    CallAfter([this] {
      themeQueued_ = false;
      if (closing_)
        return;
      auto pending = std::move(pendingThemeWindows_);
      pendingThemeWindows_.clear();
      const bool full = fullThemeQueued_;
      fullThemeQueued_ = false;
      if (full)
        theme(this);
      else {
        // Coalesce children under queued parents; never retain raw window
        // pointers across events.
        std::set<wxWindow *> roots;
        for (auto &ref : pending)
          if (auto *p = ref.get())
            roots.insert(p);
        for (auto *p : roots) {
          bool covered = false;
          for (auto *parent = p->GetParent(); parent;
               parent = parent->GetParent())
            if (roots.count(parent)) {
              covered = true;
              break;
            }
          if (!covered)
            theme(p);
        }
      }
    });
  }
  std::chrono::steady_clock::time_point nextViewPoll_{};
  void pollJobs() {
    for (auto *t : terminals_)
      t->poll();
    retiredTerminals_.erase(
        std::remove_if(retiredTerminals_.begin(), retiredTerminals_.end(),
                       [](const auto &t) { return t->finished(); }),
        retiredTerminals_.end());
    bool changed = host_.pollJobs();
    auto now = std::chrono::steady_clock::now();
    if (now >= nextViewPoll_) {
      nextViewPoll_ = now + std::chrono::milliseconds(350);
      changed = host_.pollViews() || changed;
    }
    if (changed)
      refresh();
    pollSearch();
    pollIndex();
    if (auto *e = dynamic_cast<SyntaxEditor *>(active()))
      e->pollSyntax();
  }
  unsigned terminalSequence_ = 0;
  void saveCore() { config_.save(home_ / "settings.json"); }
  wxMenu *recentFilesMenu_ = nullptr, *recentFoldersMenu_ = nullptr;
  std::map<int, std::string> recentFileActions_, recentFolderActions_;
  bool recentMenusQueued_ = false;
  void populateRecentMenu(wxMenu *menu, const RecentPaths &paths,
                          std::map<int, std::string> &actions) {
    if (!menu)
      return;
    actions.clear();
    while (menu->GetMenuItemCount())
      menu->Destroy(menu->FindItemByPosition(0));
    if (paths.empty()) {
      auto *item = menu->Append(wxID_ANY, "(No recent items)");
      item->Enable(false);
    } else {
      for (const auto &path : paths) {
        // A path is data, never a mnemonic or accelerator.
        auto label = W(path);
        label.Replace("&", "&&");
        label.Replace("\t", " ");
        label.Replace("\n", " ");
        label.Replace("\r", " ");
        auto *item = menu->Append(wxID_ANY, label);
        actions.emplace(item->GetId(), path);
      }
      menu->AppendSeparator();
    }
    auto *clear = menu->Append(wxID_ANY, "Clear History");
    clear->Enable(!paths.empty());
    actions.emplace(clear->GetId(), std::string{});
  }
  void refreshRecentMenus() {
    populateRecentMenu(recentFilesMenu_, config_.recentFiles,
                       recentFileActions_);
    populateRecentMenu(recentFoldersMenu_, config_.recentFolders,
                       recentFolderActions_);
  }
  void recentChanged() {
    if (!recentMenusQueued_) {
      recentMenusQueued_ = true;
      CallAfter([this] {
        recentMenusQueued_ = false;
        if (!closing_)
          refreshRecentMenus();
      });
    }
    // A history write failure must not undo an already opened document or
    // workspace.
    try {
      saveCore();
    } catch (const std::exception &e) {
      SetStatusText(W(std::string("Cannot save recent history: ") + e.what()));
    }
  }
  void rememberRecent(const fs::path &p, bool folder) {
    if (rememberRecentPath(folder ? config_.recentFolders : config_.recentFiles,
                           p))
      recentChanged();
  }
  void addRecentMenus(wxMenu *file) {
    recentFilesMenu_ = new wxMenu;
    recentFoldersMenu_ = new wxMenu;
    file->AppendSubMenu(recentFilesMenu_, "Recent Files");
    file->AppendSubMenu(recentFoldersMenu_, "Recent Folders");
    auto bind = [this](wxMenu *menu, bool folder) {
      menu->Bind(wxEVT_MENU, [this, folder](wxCommandEvent &event) {
        const auto &actions =
            folder ? recentFolderActions_ : recentFileActions_;
        auto i = actions.find(event.GetId());
        if (i == actions.end()) {
          event.Skip();
          return;
        }
        auto path = i->second; // Copy before updating history.
        action([&] {
          if (path.empty()) {
            auto &list = folder ? config_.recentFolders : config_.recentFiles;
            list.clear();
            recentChanged();
            return;
          }
          if (folder)
            changeFolder(false, pathFromUtf8(path));
          else
            openFile(pathFromUtf8(path));
        });
      });
    };
    bind(recentFilesMenu_, false);
    bind(recentFoldersMenu_, true);
    refreshRecentMenus();
  }
  std::vector<TerminalProfile> profiles(const CoreSettings &c) const {
    auto p = terminalProfiles();
    p.insert(p.end(), c.customTerminalProfiles.begin(),
             c.customTerminalProfiles.end());
    return p;
  }
  void newTerminal(const std::string &name = {}) {
    auto available = profiles(config_);
    auto desired = name.empty() ? config_.defaultTerminalProfile : name;
    auto i = std::find_if(available.begin(), available.end(),
                          [&](const auto &p) { return p.name == desired; });
    auto profile = i == available.end() ? available.front() : *i;
    SlowOperation timing(home_ / "performance.log", "terminal.create");
    auto *t = new TerminalPane(
        output_, root_.empty() ? F(wxGetHomeDir()) : root_, config_, profile);
    terminals_.push_back(t);
    t->start();
    output_->AddPage(
        t, W(profile.name + " " + std::to_string(++terminalSequence_)), true);
    showPane("output", true);
    theme(t);
    output_->Layout();
    t->Layout();
    t->widget->resizeTerminal();
    t->widget->SetFocus();
  }
  void chooseTerminalProfile(bool setDefault = false) {
    auto available = profiles(config_);
    wxArrayString names;
    for (const auto &p : available)
      names.Add(W(p.name));
    wxSingleChoiceDialog dialog(this,
                                setDefault ? "Choose default terminal profile"
                                           : "Open terminal with profile",
                                "Terminal Profiles", names);
    auto selected = names.Index(W(config_.defaultTerminalProfile));
    dialog.SetSelection(selected == wxNOT_FOUND ? 0 : selected);
    if (dialog.ShowModal() != wxID_OK)
      return;
    auto name = S(dialog.GetStringSelection());
    if (setDefault) {
      config_.defaultTerminalProfile = name;
      saveCore();
    } else
      newTerminal(name);
  }
  void showWorkspaceTab(wxWindow *p) {
    const auto i = workspace_->FindTab(p);
    if (i == wxNOT_FOUND)
      return;
    workspace_->SetSelection(i);
    showPane("workspace", true);
    theme(p);
  }
  void selectWorkspaceTab() {
    auto list = host_.workspaceFactories();
    if (list.empty()) {
      warn("No loaded plugin Workspace views");
      return;
    }
    wxArrayString names;
    for (auto &x : list)
      names.Add(W(x.second));
    wxSingleChoiceDialog d(this, "Select a plugin Workspace tab", "Workspace",
                           names);
    if (d.ShowModal() != wxID_OK)
      return;
    if (d.GetSelection() == wxNOT_FOUND)
      return;
    auto id = host_.open(list.at(d.GetSelection()).first);
    refresh();
    if (id && pages_.count(id))
      showWorkspaceTab(pages_.at(id));
  }

  TerminalPane *selectedTerminal() {
    return dynamic_cast<TerminalPane *>(output_->GetCurrentPage());
  }
  void closeTerminal(TerminalPane *t) {
    if (!t)
      return;
    t->session.requestClose();
    retiredTerminals_.push_back(t->transport);
    terminals_.erase(std::remove(terminals_.begin(), terminals_.end(), t),
                     terminals_.end());
    auto i = output_->FindTab(t);
    if (i != wxNOT_FOUND)
      output_->DeletePage(i);
  }
  void closeTerminals() {
    while (!terminals_.empty())
      closeTerminal(terminals_.back());
  }
  void editorOptions(wxStyledTextCtrl *e) {
    e->SetTabWidth(config_.tabWidth);
    e->SetUseTabs(config_.useTabs);
    e->SetMarginWidth(0, config_.lineNumbers ? 45 : 0);
    e->SetWrapMode(config_.wrap ? wxSTC_WRAP_WORD : wxSTC_WRAP_NONE);
    auto font =
        wxFont(wxFontInfo(config_.fontSize).Family(wxFONTFAMILY_TELETYPE));
    if (config_.font != "monospace" && !config_.font.empty())
      font.SetFaceName(W(config_.font));
    if (!dynamic_cast<SyntaxEditor *>(e))
      e->StyleSetFont(wxSTC_STYLE_DEFAULT, font);
  }
  wxColour syntaxColor(const std::string &role) const {
    auto i = config_.syntaxColors.find(role);
    if (i == config_.syntaxColors.end())
      return color("syntax." + role);
    auto c = dodev::theme::readable(
        dodev::theme::parse(i->second, {0, 0, 0}),
        dodev::theme::parse(host_.roles().at("editor.background"), {0, 0, 0}));
    return wxColour(c.r, c.g, c.b);
  }

  Tabs *workspace_ = nullptr, *editor_ = nullptr, *output_ = nullptr;
  wxPanel *searchPage_ = nullptr;
  wxTextCtrl *searchText_ = nullptr, *searchInclude_ = nullptr,
             *searchExclude_ = nullptr;
  wxCheckBox *searchCase_ = nullptr, *searchWord_ = nullptr,
             *searchRegex_ = nullptr;
  wxListCtrl *searchList_ = nullptr;
  wxStaticText *searchStatus_ = nullptr;
  std::vector<SearchHit> searchHits_;
  std::vector<std::pair<std::string, std::function<void()>>> paletteCommands_;
  wxTreeCtrl *files_ = nullptr;
  wxAuiManager docking_;
  bool dockReady_ = false;
  std::map<void *, fs::path> fileNodes_;
  std::set<void *> populated_;
  void populateFiles(const wxTreeItemId &item) {
    if (!item.IsOk() || !fileNodes_.count(item.GetID()) ||
        populated_.count(item.GetID()))
      return;
    populated_.insert(item.GetID());
    for (const auto &entry :
         workspaceEntries(root_, fileNodes_.at(item.GetID()))) {
      auto child = files_->AppendItem(item, P(entry.path.filename()));
      fileNodes_[child.GetID()] = entry.path;
      if (entry.directory)
        files_->SetItemHasChildren(child, true);
    }
  }
  std::vector<fs::path> fileClipboard_;
  bool cutFiles_ = false;
  std::vector<fs::path> fileSelection() {
    wxArrayTreeItemIds ids;
    files_->GetSelections(ids);
    std::vector<fs::path> result;
    for (size_t i = 0; i < ids.GetCount(); ++i) {
      auto it = fileNodes_.find(ids[i].GetID());
      if (it != fileNodes_.end())
        result.push_back(it->second);
    }
    return result;
  }
  void publishFileSelection() {
    std::string data;
    for (auto &p : fileSelection()) {
      auto value = pathToUtf8(p);
      data += std::to_string(value.size()) + ":" + value;
    }
    host_.fileSelection(std::move(data));
  }
  void requireClosed(const std::vector<fs::path> &paths) {
    for (auto &d : docs_)
      if (!d.second.empty())
        for (auto &p : paths)
          if (fileops::within(p, fs::weakly_canonical(d.second)))
            throw std::runtime_error(
                "Close open editor documents in the selection before moving or "
                "deleting files");
  }
  void copyFiles(bool cut) {
    auto paths = fileops::selected(root_, fileSelection());
    if (paths.empty())
      return;
    fileClipboard_ = std::move(paths);
    cutFiles_ = cut;
    SetStatusText(cut ? "Files cut; choose Paste"
                      : "Files copied; choose Paste");
  }
  void pasteFiles(fs::path dest = {}) {
    if (fileClipboard_.empty())
      return;
    if (dest.empty()) {
      auto paths = fileSelection();
      if (paths.size() > 1)
        throw std::runtime_error("Select one paste destination");
      dest = paths.empty() ? root_ : paths.front();
    }
    if (!fs::is_directory(dest))
      dest = dest.parent_path();
    try {
      if (cutFiles_)
        requireClosed(fileClipboard_);
      fileops::transfer(root_, fileClipboard_, dest, cutFiles_);
      if (cutFiles_)
        fileClipboard_.clear();
    } catch (...) {
      resetFiles();
      throw;
    }
    resetFiles();
  }
  void deleteFiles() {
    auto paths = fileops::selected(root_, fileSelection());
    if (paths.empty())
      return;
    requireClosed(paths);
    if (wxMessageBox(W("Permanently delete " + std::to_string(paths.size()) +
                       " selected item(s), including folder contents?"),
                     "Confirm deletion",
                     wxYES_NO | wxNO_DEFAULT | wxICON_WARNING, this) != wxYES)
      return;
    try {
      for (auto &p : paths)
        fs::remove_all(p);
    } catch (...) {
      resetFiles();
      throw;
    }
    resetFiles();
  }
  void resetFiles() {
    files_->DeleteAllItems();
    fileNodes_.clear();
    populated_.clear();
    host_.fileSelection({});
    if (root_.empty()) {
      files_->AddRoot("No folder open");
      return;
    }
    auto item =
        files_->AddRoot(P(root_.filename().empty() ? root_ : root_.filename()));
    fileNodes_[item.GetID()] = root_;
    populateFiles(item);
    files_->Expand(item);
  }
  void showPane(const char *name, bool show) {
    auto &pane = docking_.GetPane(name);
    if (pane.IsShown() != show) {
      pane.Show(show);
      docking_.Update();
    }
    if (show)
      queueTheme(pane.frame ? static_cast<wxWindow *>(pane.frame)
                            : pane.window);
  }
  void togglePane(const char *name) {
    showPane(name, !docking_.GetPane(name).IsShown());
  }
  void resetLayout() {
    docking_.GetPane("workspace").Dock().Left().Show().BestSize(280, 500);
    docking_.GetPane("output").Dock().Bottom().Show().BestSize(600, 200);
    docking_.Update();
    theme(this);
  }

  std::map<wxStyledTextCtrl *, fs::path> docs_;
  std::map<Dodev2View, wxPanel *> pages_;
  std::map<Dodev2View, View> rendered_;
  std::map<Dodev2View, std::map<std::string, wxTextCtrl *>> readOnlyControls_;
  std::map<Dodev2View, std::map<std::string, wxListCtrl *>> tables_;
  std::map<Dodev2View, std::map<std::string, std::vector<std::string>>>
      tableRows_;
  std::map<Dodev2View, std::map<std::string, wxChoice *>> choices_;
  std::map<Dodev2View, std::map<std::string, wxCheckBox *>> checks_;
  std::map<wxPanel *, Dodev2View> reverse_;
  fs::path root_;
  bool refreshing_ = false;
  wxColour color(const std::string &role) const {
    return wxColour(W(host_.roles().at(role)));
  }
  void theme(wxWindow *w) {
    struct FreezeGuard {
      wxWindow *w;
      explicit FreezeGuard(wxWindow *p) : w(p) {
        if (w)
          w->Freeze();
      }
      ~FreezeGuard() {
        if (w)
          w->Thaw();
      }
    } freeze(w == this && !applyingTheme_ && IsShown() ? w : nullptr);
    struct Guard {
      bool &flag;
      bool previous;
      explicit Guard(bool &f) : flag(f), previous(f) { flag = true; }
      ~Guard() { flag = previous; }
    } guard(applyingTheme_);
    if (w == this && nativeThemeName_ != host_.themeName()) {
      nativePalette(host_.roles());
      nativeThemeName_ = host_.themeName();
    }
    std::string role = "panel";
    if (dynamic_cast<wxTopLevelWindow *>(w))
      role = "window";
    if (auto *n = dynamic_cast<Tabs *>(w)) {
      n->applyPalette(host_.themeName(), color("tab.inactive.background"),
                      color("tab.active.background"), color("panel.foreground"),
                      color("button.background"), color("accent"));
    } else if (dynamic_cast<wxAuiTabCtrl *>(w))
      role = "tab.inactive";
    else if (dynamic_cast<wxTextCtrl *>(w))
      role = "input";
    else if (dynamic_cast<wxButton *>(w))
      role = "button";
    else if (dynamic_cast<wxListCtrl *>(w) || dynamic_cast<wxTreeCtrl *>(w))
      role = "table";
    else if (dynamic_cast<wxChoice *>(w) || dynamic_cast<wxSpinCtrl *>(w) ||
             dynamic_cast<wxListBox *>(w) ||
             dynamic_cast<wxCheckListBox *>(w) || dynamic_cast<wxComboBox *>(w))
      role = "input";
    else if (dynamic_cast<WxTerminal *>(w) || dynamic_cast<TerminalPane *>(w))
      role = "terminal";
    else if (dynamic_cast<StaticHtml *>(w))
      role = "editor";
    else if (dynamic_cast<wxStyledTextCtrl *>(w))
      role = "editor";
    // Preserve the custom paint path of terminal/STC; native panels still need
    // an explicit background.
    if (!dynamic_cast<Tabs *>(w) && !dynamic_cast<SyntaxEditor *>(w)) {
      auto bg = color(role + ".background"), fg = color(role + ".foreground");
      if (w->GetBackgroundColour() != bg)
        w->SetBackgroundColour(bg);
      if (w->GetForegroundColour() != fg)
        w->SetForegroundColour(fg);
    }
    if (w != this && dynamic_cast<wxTopLevelWindow *>(w)) {
      auto *mgr = wxAuiManager::GetManager(w);
      if (mgr && mgr->GetManagedWindow() == w)
        applyDockArt(*mgr, color("panel.background"), color("panel.background"),
                     color("button.background"), color("panel.foreground"));
    }
    if (auto *l = dynamic_cast<wxListCtrl *>(w))
      l->SetTextColour(color("table.foreground"));
    if (auto *html = dynamic_cast<StaticHtml *>(w))
      html->palette(color("editor.background"), color("editor.foreground"));
    if (auto *t = dynamic_cast<TerminalPane *>(w)) {
      t->screen.setScrollbackLimit(config_.scrollback);
      t->widget->setTheme(
          color("terminal.background"), color("terminal.foreground"),
          color("selection.background"), config_.fontSize, W(config_.font));
    }
    if (auto *e = dynamic_cast<wxStyledTextCtrl *>(w)) {
      if (!dynamic_cast<SyntaxEditor *>(e) || e->GetParent() == editor_)
        editorOptions(e);
      if (auto *syn = dynamic_cast<SyntaxEditor *>(e)) {
        if (e->GetParent() == editor_) {
          auto font = wxFont(
              wxFontInfo(config_.fontSize).Family(wxFONTFAMILY_TELETYPE));
          if (config_.font != "monospace" && !config_.font.empty())
            font.SetFaceName(W(config_.font));
          syn->applySyntax(host_.roles(), config_.theme, config_.syntaxRules,
                           font, config_.syntax);
        }
      } else {
        e->StyleSetBackground(wxSTC_STYLE_DEFAULT, color("editor.background"));
        e->StyleSetForeground(wxSTC_STYLE_DEFAULT, color("editor.foreground"));
        e->StyleClearAll();
      }
      if (!dynamic_cast<SyntaxEditor *>(e) || e->GetParent() == editor_) {
        e->StyleSetForeground(wxSTC_STYLE_LINENUMBER,
                              color("editor.lineNumber"));
        e->StyleSetBackground(wxSTC_STYLE_LINENUMBER,
                              color("panel.background"));
        e->SetCaretForeground(color("editor.caret"));
        e->SetSelBackground(true, color("selection.background"));
        e->SetSelForeground(true, color("selection.foreground"));
        e->SetFoldMarginColour(true, color("panel.background"));
        e->SetFoldMarginHiColour(true, color("panel.background"));
        if (!dynamic_cast<SyntaxEditor *>(e))
          e->Colourise(0, -1);
      }
    }
    for (auto *child : w->GetChildren())
      theme(child);
    w->Refresh(false);
    if (w == this && dockReady_) {
      applyDockArt(docking_, color("window.background"),
                   color("panel.background"), color("button.background"),
                   color("panel.foreground"));
      // The floating frame's manager is a clone, not the main manager.
      for (auto *top : wxTopLevelWindows) {
        if (top == this)
          continue;
        bool child = false;
        for (auto *parent = top->GetParent(); parent;
             parent = parent->GetParent())
          if (parent == this) {
            child = true;
            break;
          }
        if (!child)
          theme(top);
      }
      // Some AUI floating frames are not returned as ordinary children.
      for (const auto *name : {"workspace", "output"}) {
        auto &pane = docking_.GetPane(name);
        if (pane.frame && pane.frame != this)
          theme(pane.frame);
      }
      if (auto *menu = GetMenuBar()) {
        menu->SetBackgroundColour(color("panel.background"));
        menu->SetForegroundColour(color("panel.foreground"));
        menu->Refresh(false);
      }
      // Colours alone do not require a docking relayout or a rebuild of plugin
      // views.
      Refresh(false);
    }
  }
  int FilterEvent(wxEvent &event) override {
    // AUI creates internal tab controls and floating frames lazily. Apply
    // after construction (not from wxEVT_CREATE itself) and after OS theme
    // changes.
    if (!closing_ && !applyingTheme_) {
      const auto type = event.GetEventType();
      if (type == wxEVT_CREATE || type == wxEVT_SHOW) {
        auto *w = dynamic_cast<wxWindow *>(event.GetEventObject());
        if (type == wxEVT_CREATE && w)
          queueTheme(w);
        else if (w && static_cast<wxShowEvent &>(event).IsShown() &&
                 (dynamic_cast<wxTopLevelWindow *>(w) ||
                  dynamic_cast<wxAuiTabCtrl *>(w)))
          queueTheme(w);
      } else if (type == wxEVT_SYS_COLOUR_CHANGED) {
        nativeThemeName_.clear();
        queueTheme(this, true);
      }
    }
    return Event_Skip;
  }
  void chooseTheme() {
    wxArrayString names;
    for (auto &p : palettes)
      names.Add(W(p.name));
    wxSingleChoiceDialog d(this, "Choose theme", "Themes", names);
    if (d.ShowModal() == wxID_OK &&
        host_.selectTheme(S(d.GetStringSelection()))) {
      config_.theme = host_.themeName();
      saveCore();
      theme(this);
    }
  }
  void warn(const std::string &s) {
    wxMessageBox(W(s), "DoDevEditor V2", wxOK | wxICON_ERROR, this);
  }
  template <class F> void action(F f) {
    try {
      f();
    } catch (const std::exception &e) {
      warn(e.what());
    }
  }
  wxStyledTextCtrl *active() {
    auto *e = dynamic_cast<wxStyledTextCtrl *>(editor_->GetCurrentPage());
    return e && docs_.count(e) ? e : nullptr;
  }
  void updateDocument() {
    auto *e = active();
    host_.document(e ? pathToUtf8(docs_[e]) : std::string(),
                   e ? S(e->GetText()) : std::string(), e != nullptr);
  }
  void applyDocument(wxStyledTextCtrl *e) {
    if (e && host_.documentDirty()) {
      auto pos = e->GetCurrentPos();
      e->BeginUndoAction();
      e->SetTargetStart(0);
      e->SetTargetEnd(e->GetTextLength());
      e->ReplaceTarget(W(host_.metadata("document.text")));
      e->EndUndoAction();
      e->GotoPos(std::min(pos, e->GetTextLength()));
    }
  }
  void openFile(fs::path p = {}) {
    if (p.empty()) {
      wxFileDialog d(this, "Open file");
      if (d.ShowModal() != wxID_OK)
        return;
      p = F(d.GetPath());
    }
    p = fs::absolute(p).lexically_normal();
    for (auto &x : docs_)
      if (x.second == p) {
        editor_->SetSelection(editor_->FindTab(x.first));
        rememberRecent(p, false);
        return;
      }
    if (!fs::is_regular_file(p)) {
      warn("File is unavailable: " + pathToUtf8(p));
      return;
    }
    auto *e = new SyntaxEditor(editor_, wxID_ANY);
    if (!e->LoadFile(P(p))) {
      e->Destroy();
      throw std::runtime_error("Cannot open file");
    }
    setup(e, p);
    docs_[e] = p;
    bindEditorMenu(e);
    editor_->AddPage(e, P(p.filename()), true);
    updateDocument();
    host_.emit("document.opened", pathToUtf8(p));
    rememberRecent(p, false);
    refresh();
  }
  void bindEditorMenu(wxStyledTextCtrl *e) {
    e->Bind(wxEVT_CONTEXT_MENU, [this, e](wxContextMenuEvent &) {
      wxMenu m;
      auto add = [&](const wxString &title, std::function<void()> cb) {
        auto id = wxWindow::NewControlId();
        m.Append(id, title);
        m.Bind(wxEVT_MENU, [this, cb](wxCommandEvent &) { action(cb); }, id);
      };
      add("Undo", [e] { e->Undo(); });
      add("Redo", [e] { e->Redo(); });
      m.AppendSeparator();
      add("Cut", [e] { e->Cut(); });
      add("Copy", [e] { e->Copy(); });
      add("Paste", [e] { e->Paste(); });
      add("Select All", [e] { e->SelectAll(); });
      m.AppendSeparator();
      add("Find...", [this] { findDocument(); });
      add("Go to Line...", [this] { goLine(); });
      for (auto &x : host_.menus())
        if (x.location == "Editor.Context")
          add(W(host_.commands().at(x.command).title),
              [this, cmd = x.command] { run(cmd); });
      e->PopupMenu(&m);
    });
  }
  // The host owns the native popup; plugins only supply identifiers.
  void requestCompletion(wxStyledTextCtrl *e, bool manual) {
    if (e != active() || !host_.hasCompletionProviders() || e->GetReadOnly() ||
        e->GetSelectionStart() != e->GetSelectionEnd())
      return;
    auto pos = e->GetCurrentPos();
    auto start = pos;
    auto identifier = [](int ch) {
      return (ch >= 'a' && ch <= 'z') || (ch >= 'A' && ch <= 'Z') ||
             (ch >= '0' && ch <= '9') || ch == '_';
    };
    while (start > 0 && identifier(e->GetCharAt(start - 1)))
      --start;
    if (pos - start > 128 || (!manual && pos == start &&
                              (start < 2 || e->GetCharAt(start - 1) != ':' ||
                               e->GetCharAt(start - 2) != ':'))) {
      if (e->AutoCompActive())
        e->AutoCompCancel();
      return;
    }
    auto prefix = S(e->GetTextRange(start, pos));
    std::string qualifier;
    if (start >= 2 && e->GetCharAt(start - 1) == ':' &&
        e->GetCharAt(start - 2) == ':') {
      auto q = start - 2;
      while (q > 0 &&
             (identifier(e->GetCharAt(q - 1)) || e->GetCharAt(q - 1) == ':'))
        --q;
      qualifier = S(e->GetTextRange(q, start - 2));
    }
    // Bounded snapshot around the caret; avoids copying multi-MB documents on
    // each key.
    auto lo = e->PositionFromLine(std::max(0, e->LineFromPosition(pos) - 300));
    auto hi = std::min(e->GetTextLength(), lo + 65536);
    if (hi < pos) {
      lo = std::max(0, pos - 32768);
      hi = std::min(e->GetTextLength(), pos + 32768);
    }
    auto snapshot = S(e->GetTextRange(lo, hi));
    auto items =
        host_.complete(prefix, qualifier, dodev::syntax::detect(docs_.at(e)),
                       manual, &snapshot);
    if (items.empty()) {
      if (e->AutoCompActive())
        e->AutoCompCancel();
      return;
    }
    std::string list;
    for (const auto &item : items) {
      if (!list.empty())
        list += ' ';
      list += item;
    }
    e->AutoCompSetSeparator(' ');
    e->AutoCompSetIgnoreCase(false);
    e->AutoCompSetChooseSingle(false);
    e->AutoCompSetAutoHide(true);
    e->AutoCompSetDropRestOfWord(true);
    e->AutoCompSetMaxHeight(12);
    e->AutoCompShow(pos - start, W(list));
  }
  void setup(wxStyledTextCtrl *e, const fs::path &p) {
    e->SetCodePage(wxSTC_CP_UTF8);
    e->SetMarginType(0, wxSTC_MARGIN_NUMBER);
    e->SetMarginMask(0, 0);
    e->SetMarginWidth(0, 45);
    e->SetMarginWidth(1, 0);
    e->SetMarginWidth(2, 0);
    e->SetTabWidth(4);
    e->SetUseTabs(false);
    e->StyleSetFont(wxSTC_STYLE_DEFAULT,
                    wxFont(wxFontInfo(11).Family(wxFONTFAMILY_TELETYPE)));
    if (auto *syn = dynamic_cast<SyntaxEditor *>(e))
      syn->setLanguage(dodev::syntax::detect(p));
    theme(e);
    e->Bind(wxEVT_STC_CHARADDED, [this, e](wxStyledTextEvent &event) {
      if (!closing_)
        requestCompletion(e, false);
      event.Skip();
    });
    e->Bind(wxEVT_KEY_DOWN, [this, e](wxKeyEvent &event) {
      if (event.GetKeyCode() == WXK_SPACE && event.ControlDown() &&
          !event.AltDown() && !event.ShiftDown() &&
          host_.hasCompletionProviders()) {
        requestCompletion(e, true);
        return;
      }
      event.Skip();
    });
  }
  void newFile() {
    auto *e = new SyntaxEditor(editor_, wxID_ANY);
    setup(e, {});
    docs_[e] = fs::path{};
    bindEditorMenu(e);
    editor_->AddPage(e, "Untitled", true);
    updateDocument();
  }
  bool save(wxStyledTextCtrl *e) {
    if (!e)
      return true;
    auto p = docs_[e];
    const bool firstSave = p.empty();
    if (firstSave) {
      wxFileDialog d(this, "Save file", wxEmptyString, wxEmptyString,
                     "All files|*", wxFD_SAVE | wxFD_OVERWRITE_PROMPT);
      if (d.ShowModal() != wxID_OK)
        return false;
      p = F(d.GetPath());
    }
    host_.document(pathToUtf8(p), S(e->GetText()), true);
    host_.emit("document.saving", pathToUtf8(p));
    applyDocument(e);
    if (!e->SaveFile(P(p))) {
      warn("Cannot save file");
      return false;
    }
    docs_[e] = p;
    if (auto *syn = dynamic_cast<SyntaxEditor *>(e))
      syn->setLanguage(dodev::syntax::detect(p));
    theme(e);
    e->SetSavePoint();
    editor_->SetPageText(editor_->FindTab(e), P(p.filename()));
    updateDocument();
    host_.emit("document.saved", pathToUtf8(p));
    if (firstSave)
      rememberRecent(p, false);
    return true;
  }
  bool confirm(wxStyledTextCtrl *e) {
    if (!e->GetModify())
      return true;
    auto r = wxMessageBox("Save modified document?", P(docs_[e]),
                          wxYES_NO | wxCANCEL | wxICON_QUESTION, this);
    return r == wxNO || (r == wxYES && save(e));
  }
  bool confirmAll() {
    for (auto &d : docs_)
      if (!confirm(d.first))
        return false;
    return true;
  }
  void changeFolder(bool close, fs::path p = {}, bool usePreference = false) {
    bool local = false;
    if (!close) {
      if (p.empty()) {
        wxDirDialog d(this, "Open folder");
        if (d.ShowModal() != wxID_OK)
          return;
        p = F(d.GetPath());
      }
      if (!fs::is_directory(p)) {
        warn("Folder is unavailable: " + pathToUtf8(p));
        return;
      }
      auto mode =
          usePreference
              ? (config_.localStorage ? wxYES : wxNO)
              : wxMessageBox(
                    "Store workspace settings inside the project (.dodev)?\nNo "
                    "= private home directory",
                    "Workspace storage",
                    wxYES_NO | wxCANCEL |
                        (config_.localStorage ? wxYES_DEFAULT : wxNO_DEFAULT),
                    this);
      if (mode == wxCANCEL)
        return;
      local = mode == wxYES;
    }
    if (!confirmAll())
      return;
    if (indexJob_)
      indexJob_->cancelled = true;
    clearSearch();
    SlowOperation timing(home_ / "performance.log", "workspace.switch");
    host_.workspace(p, local);
    fileClipboard_.clear();
    closeTerminals();
    for (auto &d : docs_) {
      auto i = editor_->FindTab(d.first);
      if (i != wxNOT_FOUND)
        editor_->DeletePage(i);
    }
    docs_.clear();
    root_ = pathFromUtf8(host_.metadata("workspace.path"));
    if (!root_.empty())
      rememberRecent(root_, true);
    resetFiles();
    clearSearch();
    refresh();
  }
  bool closePage(Tabs *n, wxWindow *page) {
    if (n == workspace_ || !page || n->FindTab(page) == wxNOT_FOUND)
      return false;
    if (auto *e = dynamic_cast<wxStyledTextCtrl *>(page); e && docs_.count(e)) {
      if (!confirm(e))
        return false;
      auto path = pathToUtf8(docs_.at(e));
      docs_.erase(e);
      n->DeletePage(n->FindTab(page));
      host_.emit("document.closed", path);
    } else if (auto *t = dynamic_cast<TerminalPane *>(page)) {
      closeTerminal(t);
    } else if (auto *p = dynamic_cast<wxPanel *>(page);
               p && reverse_.count(p)) {
      if (!host_.close(reverse_.at(p)))
        return false;
      refresh();
    } else
      return false;
    updateDocument();
    return true;
  }
  void closeTab() { closePage(editor_, editor_->GetCurrentPage()); }
  void closeGroup(Tabs *n, wxWindow *keep) {
    if (n == workspace_)
      return;
    // Refresh recreates plugin panels. Track host view IDs, not stale pointers.
    Dodev2View kept = 0;
    if (auto *p = dynamic_cast<wxPanel *>(keep); p && reverse_.count(p))
      kept = reverse_.at(p);
    std::vector<wxWindow *> ordinary;
    std::vector<Dodev2View> ids;
    for (size_t i = 0; i < n->GetPageCount(); ++i) {
      auto *p = n->GetPage(i);
      if (p == keep)
        continue;
      if (auto *panel = dynamic_cast<wxPanel *>(p);
          panel && reverse_.count(panel))
        ids.push_back(reverse_.at(panel));
      else
        ordinary.push_back(p);
    }
    for (auto *p : ordinary)
      if (!closePage(n, p))
        return;
    for (auto id : ids)
      if (id != kept)
        host_.close(id);
    refresh();
  }
  void bindTabs(Tabs *n) {
    n->Bind(wxEVT_AUINOTEBOOK_PAGE_CLOSE, [this, n](wxAuiNotebookEvent &e) {
      auto i = e.GetSelection();
      e.Veto();
      if (n == workspace_ || i < 0 || size_t(i) >= n->GetPageCount())
        return;
      auto *p = n->GetPage(i);
      wxWeakRef<wxWindow> ref(p);
      CallAfter([this, n, ref] {
        if (!closing_ && ref.get())
          action([&] { closePage(n, ref.get()); });
      });
    });
    n->Bind(wxEVT_AUINOTEBOOK_TAB_RIGHT_UP, [this, n](wxAuiNotebookEvent &e) {
      if (n == workspace_)
        return;
      auto i = e.GetSelection();
      if (i < 0 || size_t(i) >= n->GetPageCount())
        return;
      auto *p = n->GetPage(i);
      wxMenu m;
      auto add = [&](const wxString &label, std::function<void()> cb) {
        auto id = wxWindow::NewControlId();
        m.Append(id, label);
        m.Bind(wxEVT_MENU, [this, cb](wxCommandEvent &) { action(cb); }, id);
      };
      add("Close", [=] { closePage(n, p); });
      add("Close Others", [=] { closeGroup(n, p); });
      add("Close All", [=] { closeGroup(n, nullptr); });
      if (auto *doc = dynamic_cast<wxStyledTextCtrl *>(p);
          doc && docs_.count(doc)) {
        add("Save", [=] { save(doc); });
        add("Copy Path", [=] { copyText(pathToUtf8(docs_.at(doc))); });
      }
      n->PopupMenu(&m);
    });
  }
  void copyText(const std::string &text) {
    if (wxTheClipboard->Open()) {
      wxTheClipboard->SetData(new wxTextDataObject(W(text)));
      wxTheClipboard->Close();
    }
  }
  void clearSearch() {
    if (searchJob_)
      searchJob_->cancelled = true;
    searchHits_.clear();
    if (searchList_)
      searchList_->DeleteAllItems();
    if (searchStatus_)
      searchStatus_->SetLabel("Search the open folder");
  }
  void goTo(const fs::path &p, size_t line, size_t column) {
    openFile(p);
    if (auto *e = active()) {
      auto n = std::min<int>(int(line ? line - 1 : 0), e->GetLineCount() - 1);
      auto start = e->PositionFromLine(n);
      auto end = e->GetLineEndPosition(n);
      e->GotoPos(std::min(end, start + int(column ? column - 1 : 0)));
      e->EnsureCaretVisible();
      e->SetFocus();
    }
  }
  void doSearch() {
    if (searchJob_) {
      searchJob_->cancelled = true;
      searchStatus_->SetLabel("Previous search stopping; try again shortly");
      return;
    }
    clearSearch();
    if (root_.empty()) {
      searchStatus_->SetLabel("Open a folder first");
      return;
    }
    try {
      SearchOptions o{
          S(searchText_->GetValue()),    S(searchInclude_->GetValue()),
          S(searchExclude_->GetValue()), searchCase_->GetValue(),
          searchWord_->GetValue(),       searchRegex_->GetValue()};
      auto root = root_;
      searchStatus_->SetLabel("Searching workspace...");
      searchJob_ =
          background<SearchResult>([root, o](const std::atomic<bool> &cancel) {
            return searchWorkspace(root, o, 1000, &cancel);
          });
    } catch (const std::exception &e) {
      searchStatus_->SetLabel(W(e.what()));
    }
  }
  void pollSearch() {
    if (!searchJob_)
      return;
    auto job = searchJob_;
    std::optional<SearchResult> result;
    std::string error;
    {
      std::lock_guard<std::mutex> lock(job->mutex);
      if (!job->ready)
        return;
      result = std::move(job->value);
      error = job->error;
    }
    searchJob_.reset();
    if (job->cancelled)
      return;
    if (!result) {
      searchStatus_->SetLabel(W(error));
      return;
    }
    auto &r = *result;
    searchHits_ = std::move(r.hits);
    searchList_->Freeze();
    for (size_t i = 0; i < searchHits_.size(); ++i) {
      auto &h = searchHits_[i];
      searchList_->InsertItem(i, P(h.path.lexically_relative(root_)));
      searchList_->SetItem(
          i, 1, W(std::to_string(h.line) + ":" + std::to_string(h.column)));
      searchList_->SetItem(i, 2, W(h.preview));
    }
    searchList_->Thaw();
    searchStatus_->SetLabel(
        W(std::to_string(searchHits_.size()) + " matches / " +
          std::to_string(r.scanned) + " files" +
          (r.limited ? " (limit reached)" : "") +
          (r.skipped ? "; skipped " + std::to_string(r.skipped) : "")));
  }
  void createSearch() {
    searchPage_ = new wxPanel(workspace_);
    auto *s = new wxBoxSizer(wxVERTICAL);
    searchPage_->SetSizer(s);
    auto field = [&](const char *label) {
      s->Add(new wxStaticText(searchPage_, wxID_ANY, label), 0, wxALL, 3);
      auto *c =
          new wxTextCtrl(searchPage_, wxID_ANY, wxEmptyString,
                         wxDefaultPosition, wxDefaultSize, wxTE_PROCESS_ENTER);
      s->Add(c, 0, wxEXPAND | wxALL, 3);
      c->Bind(wxEVT_TEXT_ENTER, [this](wxCommandEvent &) { doSearch(); });
      return c;
    };
    searchText_ = field("Search");
    auto *flags = new wxBoxSizer(wxHORIZONTAL);
    searchCase_ = new wxCheckBox(searchPage_, wxID_ANY, "Aa");
    searchWord_ = new wxCheckBox(searchPage_, wxID_ANY, "Word");
    searchRegex_ = new wxCheckBox(searchPage_, wxID_ANY, "Regex");
    for (auto *c : {searchCase_, searchWord_, searchRegex_})
      flags->Add(c, 0, wxALL, 3);
    s->Add(flags);
    searchInclude_ = field("Files to include (e.g. *.cpp,*.h)");
    searchExclude_ = field("Files to exclude");
    auto *b = new wxButton(searchPage_, wxID_ANY, "Search");
    s->Add(b, 0, wxEXPAND | wxALL, 3);
    b->Bind(wxEVT_BUTTON, [this](wxCommandEvent &) { doSearch(); });
    auto *cancel = new wxButton(searchPage_, wxID_ANY, "Cancel Search");
    s->Add(cancel, 0, wxALL | wxEXPAND, 3);
    cancel->Bind(wxEVT_BUTTON, [this](wxCommandEvent &) {
      clearSearch();
      searchStatus_->SetLabel("Search cancelled");
    });
    searchStatus_ =
        new wxStaticText(searchPage_, wxID_ANY, "Search the open folder");
    s->Add(searchStatus_, 0, wxALL, 3);
    searchList_ = new wxListCtrl(searchPage_, wxID_ANY, wxDefaultPosition,
                                 wxDefaultSize, wxLC_REPORT | wxLC_SINGLE_SEL);
    searchList_->InsertColumn(0, "File", wxLIST_FORMAT_LEFT, 130);
    searchList_->InsertColumn(1, "Line:Col", wxLIST_FORMAT_LEFT, 70);
    searchList_->InsertColumn(2, "Match", wxLIST_FORMAT_LEFT, 240);
    s->Add(searchList_, 1, wxEXPAND | wxALL, 3);
    searchList_->Bind(wxEVT_LIST_ITEM_ACTIVATED, [this](wxListEvent &e) {
      auto i = e.GetIndex();
      if (i >= 0 && size_t(i) < searchHits_.size())
        action([&] {
          auto h = searchHits_[i];
          goTo(h.path, h.line, h.column);
        });
    });
    workspace_->AddPage(searchPage_, "Search");
  }
  void focusSearch() {
    showWorkspaceTab(searchPage_);
    searchText_->SetFocus();
    searchText_->SelectAll();
  }
  static std::string fold(std::string s) {
    for (auto &c : s)
      c = char(std::tolower(static_cast<unsigned char>(c)));
    return s;
  }
  int quickSelect(const wxString &title,
                  const std::vector<std::string> &labels) {
    wxDialog d(this, wxID_ANY, title, wxDefaultPosition, wxSize(640, 420),
               wxDEFAULT_DIALOG_STYLE | wxRESIZE_BORDER);
    auto *s = new wxBoxSizer(wxVERTICAL);
    auto *input = new wxTextCtrl(&d, wxID_ANY, wxEmptyString, wxDefaultPosition,
                                 wxDefaultSize, wxTE_PROCESS_ENTER);
    auto *list = new wxListBox(&d, wxID_ANY);
    s->Add(input, 0, wxEXPAND | wxALL, 6);
    s->Add(list, 1, wxEXPAND | wxALL, 6);
    std::vector<size_t> visible;
    int result = -1;
    auto filter = [&] {
      list->Clear();
      visible.clear();
      auto q = fold(S(input->GetValue()));
      for (size_t i = 0; i < labels.size() && visible.size() < 500; ++i)
        if (fold(labels[i]).find(q) != std::string::npos) {
          visible.push_back(i);
          list->Append(W(labels[i]));
        }
      if (!visible.empty())
        list->SetSelection(0);
    };
    auto accept = [&] {
      auto i = list->GetSelection();
      if (i != wxNOT_FOUND) {
        result = int(visible.at(i));
        d.EndModal(wxID_OK);
      }
    };
    input->Bind(wxEVT_TEXT, [&](wxCommandEvent &) { filter(); });
    input->Bind(wxEVT_TEXT_ENTER, [&](wxCommandEvent &) { accept(); });
    input->Bind(wxEVT_KEY_DOWN, [&](wxKeyEvent &e) {
      if (e.GetKeyCode() == WXK_DOWN || e.GetKeyCode() == WXK_UP) {
        auto i = list->GetSelection();
        if (!visible.empty())
          list->SetSelection(
              std::clamp(i + (e.GetKeyCode() == WXK_DOWN ? 1 : -1), 0,
                         int(visible.size() - 1)));
      } else
        e.Skip();
    });
    list->Bind(wxEVT_LISTBOX_DCLICK, [&](wxCommandEvent &) { accept(); });
    auto *buttons = d.CreateStdDialogButtonSizer(wxOK | wxCANCEL);
    s->Add(buttons, 0, wxEXPAND | wxALL, 6);
    d.Bind(wxEVT_BUTTON, [&](wxCommandEvent &) { accept(); }, wxID_OK);
    d.SetSizer(s);
    filter();
    theme(&d);
    input->SetFocus();
    d.ShowModal();
    return result;
  }
  void quickFile() {
    if (root_.empty()) {
      warn("Open a folder first");
      return;
    }
    if (indexJob_)
      return;
    indexRoot_ = root_;
    SetStatusText("Indexing workspace for Quick Open...");
    auto root = root_;
    try {
      indexJob_ =
          background<FileIndex>([root](const std::atomic<bool> &cancel) {
            return indexWorkspace(root, 20000, &cancel);
          });
    } catch (const std::exception &e) {
      SetStatusText("");
      warn(e.what());
    }
  }
  void pollIndex() {
    if (!indexJob_)
      return;
    auto job = indexJob_;
    std::optional<FileIndex> result;
    std::string error;
    {
      std::lock_guard<std::mutex> lock(job->mutex);
      if (!job->ready)
        return;
      result = std::move(job->value);
      error = job->error;
    }
    indexJob_.reset();
    SetStatusText("");
    if (job->cancelled)
      return;
    if (!result) {
      warn(error);
      return;
    }
    if (root_ != indexRoot_)
      return;
    auto root = indexRoot_;
    auto &index = *result;
    std::vector<std::string> names;
    names.reserve(index.files.size());
    for (auto &p : index.files)
      names.push_back(pathToUtf8(p.lexically_relative(root)));
    int i = quickSelect(
        index.limited ? "Quick Open (index limited)" : "Quick Open", names);
    if (i >= 0 && root_ == root)
      action([&] { openFile(index.files.at(i)); });
  }
  void commandPalette() {
    auto commands = paletteCommands_;
    for (auto &x : host_.commands()) {
      auto label = x.second.title + " [" + x.first + "]";
      commands.push_back({label, [this, id = x.first] { run(id); }});
    }
    std::vector<std::string> labels;
    for (auto &c : commands)
      labels.push_back(c.first);
    int i = quickSelect("Command Palette", labels);
    if (i >= 0)
      commands.at(i).second();
  }
  void findDocument() {
    auto *e = active();
    if (!e)
      return;
    wxTextEntryDialog d(this, "Find text", "Find in document",
                        e->GetSelectedText());
    if (d.ShowModal() != wxID_OK || d.GetValue().empty())
      return;
    auto q = d.GetValue();
    e->SetTargetStart(e->GetSelectionEnd());
    e->SetTargetEnd(e->GetTextLength());
    e->SetSearchFlags(0);
    if (e->SearchInTarget(q) < 0) {
      e->SetTargetStart(0);
      e->SetTargetEnd(e->GetTextLength());
      if (e->SearchInTarget(q) < 0) {
        wxMessageBox("No match", "Find", wxOK, this);
        return;
      }
    }
    e->SetSelection(e->GetTargetStart(), e->GetTargetEnd());
    e->EnsureCaretVisible();
  }
  void goLine() {
    auto *e = active();
    if (!e)
      return;
    wxTextEntryDialog d(this, "Line number", "Go to Line");
    long n;
    if (d.ShowModal() == wxID_OK && d.GetValue().ToLong(&n) && n > 0) {
      e->GotoLine(int(std::min<long>(n, e->GetLineCount()) - 1));
      e->EnsureCaretVisible();
    }
  }
  Tabs *notebook(int l) {
    return l == DODEV2_WORKSPACE ? workspace_
           : l == DODEV2_OUTPUT  ? output_
                                 : editor_;
  }
  void syncInput(Dodev2View id, const std::string &key,
                 const std::string &value) {
    if (!host_.setValue(id, key, value))
      return;
    auto i = rendered_.find(id);
    if (i != rendered_.end())
      for (auto &c : i->second.controls)
        if (c.id == key) {
          c.value = value;
          break;
        }
  }
  // Update supported controls in place: live tables and payload/status changes
  // must not rebuild notebook pages or steal focus from editable controls.
  void fillTable(wxListCtrl *table, const View &v, const Control &c,
                 bool initial = false) {
    auto data = dodev::sdk::decodeTable(c.value);
    auto &ids = tableRows_[v.id][c.id];
    auto top = table->GetTopItem();
    std::string topId = top >= 0 && size_t(top) < ids.size() ? ids[top] : "";
    table->Freeze();
    if (initial || size_t(table->GetColumnCount()) != data.columns.size()) {
      table->ClearAll();
      for (size_t j = 0; j < data.columns.size(); ++j)
        table->InsertColumn(j, W(data.columns[j]));
    } else {
      table->DeleteAllItems();
      for (size_t j = 0; j < data.columns.size(); ++j) {
        wxListItem column;
        column.SetText(W(data.columns[j]));
        table->SetColumn(j, column);
      }
    }
    ids.clear();
    long restore = -1;
    for (size_t j = 0; j < data.rows.size(); ++j) {
      auto &row = data.rows[j];
      ids.push_back(row.id);
      table->InsertItem(j, row.cells.empty() ? wxString{} : W(row.cells[0]));
      for (size_t k = 1; k < row.cells.size(); ++k)
        table->SetItem(j, k, W(row.cells[k]));
      if (!row.foreground.empty() || !row.background.empty()) {
        auto bg = row.background.empty() ? color("table.background")
                                         : wxColour(W(row.background));
        auto fg = row.foreground.empty() ? color("table.foreground")
                                         : wxColour(W(row.foreground));
        table->SetItemBackgroundColour(j, bg);
        table->SetItemTextColour(j, readableWx(fg, bg));
      }
      if (row.id == c.selection)
        table->SetItemState(j, wxLIST_STATE_SELECTED, wxLIST_STATE_SELECTED);
      if (row.id == topId)
        restore = j;
    }
    if (initial)
      for (size_t j = 0; j < data.columns.size(); ++j)
        table->SetColumnWidth(j, v.factory == "journal.capture" && j == 4
                                     ? 360
                                     : wxLIST_AUTOSIZE_USEHEADER);
    if (restore >= 0)
      table->EnsureVisible(restore);
    table->Thaw();
  }
  bool updateReadOnly(const View &next) {
    auto old = rendered_.find(next.id);
    if (old == rendered_.end())
      return false;
    auto structure = next;
    for (size_t i = 0;
         i < structure.controls.size() && i < old->second.controls.size();
         ++i) {
      structure.controls[i].value = old->second.controls[i].value;
      structure.controls[i].selection = old->second.controls[i].selection;
    }
    if (!sameView(old->second, structure))
      return false;
    auto id = next.id;
    for (size_t i = 0; i < next.controls.size(); ++i) {
      auto &a = old->second.controls[i];
      auto &b = next.controls[i];
      if (a.value == b.value && a.selection == b.selection)
        continue;
      if (!readOnlyControls_[id].count(b.id) && !tables_[id].count(b.id) &&
          !choices_[id].count(b.id) && !checks_[id].count(b.id))
        return false;
    }
    for (size_t i = 0; i < next.controls.size(); ++i) {
      auto &a = old->second.controls[i];
      auto &b = next.controls[i];
      if (a.value == b.value && a.selection == b.selection)
        continue;
      if (auto it = readOnlyControls_[id].find(b.id);
          it != readOnlyControls_[id].end())
        it->second->ChangeValue(W(b.value));
      else if (auto it = tables_[id].find(b.id); it != tables_[id].end()) {
        if (a.value != b.value)
          fillTable(it->second, next, b);
      } else if (auto it = choices_[id].find(b.id); it != choices_[id].end())
        it->second->SetStringSelection(W(b.value));
      else if (auto it = checks_[id].find(b.id); it != checks_[id].end())
        it->second->SetValue(b.value == "true");
    }
    old->second = next;
    return true;
  }
  void refresh() {
    if (refreshing_)
      return;
    SlowOperation timing(home_ / "performance.log", "ui.refresh");
    refreshing_ = true;
    struct Reset {
      bool &flag;
      ~Reset() { flag = false; }
    } reset{refreshing_};
    auto *selected = editor_->GetCurrentPage();
    auto *wsSelected = dynamic_cast<wxPanel *>(workspace_->GetCurrentPage());
    auto wsId = wsSelected && reverse_.count(wsSelected)
                    ? reverse_.at(wsSelected)
                    : Dodev2View(0);
    auto *outSelected = dynamic_cast<wxPanel *>(output_->GetCurrentPage());
    auto outId = outSelected && reverse_.count(outSelected)
                     ? reverse_.at(outSelected)
                     : Dodev2View(0);
    Dodev2View prev = 0;
    if (auto *p = dynamic_cast<wxPanel *>(selected)) {
      auto i = reverse_.find(p);
      if (i != reverse_.end())
        prev = i->second;
    }
    std::set<Dodev2View> previous;
    for (auto &p : pages_)
      previous.insert(p.first);
    for (auto *n : {workspace_, editor_, output_})
      for (int i = int(n->GetPageCount()) - 1; i >= 0; --i) {
        auto *p = dynamic_cast<wxPanel *>(n->GetPage(i));
        if (!p || !reverse_.count(p))
          continue;
        auto id = reverse_.at(p);
        auto next = host_.views().find(id);
        if (next != host_.views().end() && rendered_.count(id) &&
            (sameView(rendered_.at(id), next->second) ||
             updateReadOnly(next->second)))
          continue;
        reverse_.erase(p);
        pages_.erase(id);
        rendered_.erase(id);
        readOnlyControls_.erase(id);
        tables_.erase(id);
        tableRows_.erase(id);
        choices_.erase(id);
        checks_.erase(id);
        n->DeletePage(i);
      }
    Dodev2View newest = 0, newOutput = 0;
    for (auto &entry : host_.views()) {
      if (pages_.count(entry.first))
        continue;
      const auto &v = entry.second;
      if (v.location == DODEV2_SETTINGS)
        continue;
      auto *n = notebook(v.location);
      wxPanel *p =
          v.controls.size() >= 12 && v.factory != "journal.capture"
              ? static_cast<wxPanel *>(new wxScrolledWindow(
                    n, wxID_ANY, wxDefaultPosition, wxDefaultSize, wxVSCROLL))
              : new wxPanel(n);
      if (auto *scroll = dynamic_cast<wxScrolledWindow *>(p))
        scroll->SetScrollRate(0, 12);
      auto *mainSizer = new wxBoxSizer(wxVERTICAL);
      p->SetSizer(mainSizer);
      wxBoxSizer *quickRow = nullptr;
      wxBoxSizer *buttons = nullptr;
      for (auto &c : v.controls) {
        auto *s = mainSizer;
        if (v.factory == "journal.capture") {
          if (c.id == "quickPayload" || c.id == "quickFrom") {
            quickRow = new wxBoxSizer(wxHORIZONTAL);
            mainSizer->Add(quickRow, 0, wxEXPAND);
          }
          if (c.id.rfind("quick", 0) == 0 && quickRow) {
            s = new wxBoxSizer(wxVERTICAL);
            quickRow->Add(s, 1, wxEXPAND);
          }
          if (c.id == "applyQuick" || c.id == "filename") {
            buttons = new wxBoxSizer(wxHORIZONTAL);
            mainSizer->Add(buttons, 0, wxEXPAND);
          }
          if (c.id == "applyQuick" || c.id == "clearQuick" ||
              c.id == "refresh" || c.id == "stop" || c.id == "filename" ||
              c.id == "visible" || c.id == "export") {
            s = new wxBoxSizer(wxVERTICAL);
            buttons->Add(s, 1, wxEXPAND);
          }
        }
        if (c.type == DODEV2_LABEL)
          s->Add(new wxStaticText(p, wxID_ANY, W(c.label)), 0, wxALL, 5);
        else if (c.type == DODEV2_BUTTON) {
          auto *b = new wxButton(p, wxID_ANY, W(c.label));
          s->Add(b, 0, wxALL | wxEXPAND, 5);
          b->Bind(wxEVT_BUTTON, [this, cmd = c.command, id = v.id](
                                    wxCommandEvent &) { run(cmd, id); });
        } else if (c.type == DODEV2_SAVE_PATH) {
          if (!c.label.empty())
            s->Add(new wxStaticText(p, wxID_ANY, W(c.label)), 0, wxALL, 5);
          auto *t = new wxTextCtrl(p, wxID_ANY, W(c.value));
          s->Add(t, 0, wxALL | wxEXPAND, 5);
          readOnlyControls_[v.id][c.id] = t;
          t->Bind(wxEVT_TEXT,
                  [this, t, id = v.id, key = c.id](wxCommandEvent &) {
                    syncInput(id, key, S(t->GetValue()));
                  });
          auto *b = new wxButton(p, wxID_ANY, "Browse Save As...");
          s->Add(b, 0, wxALL | wxEXPAND, 5);
          b->Bind(wxEVT_BUTTON,
                  [this, t, filter = c.command](wxCommandEvent &) {
                    wxFileDialog d(this, "Save package", wxEmptyString,
                                   "package.zip", W(filter), wxFD_SAVE);
                    if (d.ShowModal() == wxID_OK)
                      t->SetValue(d.GetPath());
                  });
        } else if (c.type == DODEV2_TEXT_FIELD ||
                   c.type == DODEV2_TEXT_VIEWER || c.type == DODEV2_TEXT_AREA ||
                   c.type == DODEV2_PASSWORD || c.type == DODEV2_STATUS_FIELD) {
          if (!c.label.empty())
            s->Add(new wxStaticText(p, wxID_ANY, W(c.label)), 0, wxALL, 5);
          auto *t = new wxTextCtrl(
              p, wxID_ANY, W(c.value), wxDefaultPosition, wxDefaultSize,
              c.type == DODEV2_TEXT_VIEWER    ? wxTE_MULTILINE | wxTE_READONLY
              : c.type == DODEV2_TEXT_AREA    ? wxTE_MULTILINE
              : c.type == DODEV2_PASSWORD     ? wxTE_PASSWORD
              : c.type == DODEV2_STATUS_FIELD ? wxTE_READONLY
                                              : 0);
          s->Add(t,
                 c.type == DODEV2_TEXT_VIEWER || c.type == DODEV2_TEXT_AREA ? 1
                                                                            : 0,
                 wxALL | wxEXPAND, 5);
          readOnlyControls_[v.id][c.id] = t;
          if (c.type != DODEV2_TEXT_VIEWER && c.type != DODEV2_STATUS_FIELD)
            t->Bind(wxEVT_TEXT,
                    [this, t, id = v.id, key = c.id](wxCommandEvent &) {
                      syncInput(id, key, S(t->GetValue()));
                    });
        } else if (c.type == DODEV2_HTML) {
          auto *html = new StaticHtml(p);
          html->content(W(c.value));
          s->Add(html, 1, wxALL | wxEXPAND, 5);
        } else if (c.type == DODEV2_IMAGE) {
          std::string bytes;
          auto nib = [](char x) {
            return x >= '0' && x <= '9'   ? x - '0'
                   : x >= 'a' && x <= 'f' ? x - 'a' + 10
                                          : -1;
          };
          if (c.value.size() % 2 == 0 && c.value.size() <= 16 * 1024 * 1024) {
            for (size_t i = 0; i < c.value.size(); i += 2) {
              auto a = nib(c.value[i]), b = nib(c.value[i + 1]);
              if (a < 0 || b < 0) {
                bytes.clear();
                break;
              }
              bytes += char(a * 16 + b);
            }
          }
          wxMemoryInputStream stream(bytes.data(), bytes.size());
          wxImage image(stream, wxBITMAP_TYPE_ANY);
          if (image.IsOk()) {
            if (c.id == "qr" &&
                (v.factory == "qr.preview" || v.factory == "packager.qr")) {
              auto *saveButton = new wxButton(p, wxID_ANY, "Save PNG As...");
              s->Add(saveButton, 0, wxALL | wxALIGN_LEFT, 5);
              saveButton->Bind(wxEVT_BUTTON, [this,
                                              id = v.id](wxCommandEvent &) {
                action([&] {
                  auto it = host_.views().find(id);
                  if (it == host_.views().end())
                    return;
                  auto control = std::find_if(
                      it->second.controls.begin(), it->second.controls.end(),
                      [](const auto &x) {
                        return x.id == "qr" && x.type == DODEV2_IMAGE;
                      });
                  if (control == it->second.controls.end())
                    return;
                  auto hex = control->value;
                  wxFileDialog d(this, "Save QR code", wxEmptyString,
                                 "qrcode.png", "PNG image (*.png)|*.png",
                                 wxFD_SAVE | wxFD_OVERWRITE_PROMPT);
                  if (d.ShowModal() != wxID_OK)
                    return;
                  auto path = F(d.GetPath());
                  if (path.extension().empty()) {
                    path += ".png";
                    if (fs::exists(path) &&
                        wxMessageBox("Replace existing PNG?",
                                     "Confirm overwrite",
                                     wxYES_NO | wxICON_WARNING, this) != wxYES)
                      return;
                  }
                  savePngHex(path, hex);
                  SetStatusText(wxString("QR code saved: ") + P(path));
                });
              });
            }
            auto *scroll = new wxScrolledWindow(p);
            auto *imageSizer = new wxBoxSizer(wxVERTICAL);
            imageSizer->Add(
                new wxStaticBitmap(scroll, wxID_ANY, wxBitmap(image)), 0, wxALL,
                5);
            scroll->SetSizer(imageSizer);
            scroll->SetScrollRate(10, 10);
            scroll->FitInside();
            s->Add(scroll, 1, wxALL | wxEXPAND, 5);
          } else
            s->Add(new wxStaticText(p, wxID_ANY, "Image decode failed"), 0,
                   wxALL, 5);
        } else if (c.type == DODEV2_TABLE) {
          auto *table =
              new wxListCtrl(p, wxID_ANY, wxDefaultPosition, wxDefaultSize,
                             wxLC_REPORT | wxLC_SINGLE_SEL);
          tables_[v.id][c.id] = table;
          fillTable(table, v, c, true);
          if (v.factory == "journal.workspace")
            table->SetMinSize(wxSize(-1, 180));
          s->Add(table, 1, wxALL | wxEXPAND, 5);
          auto select = [this, id = v.id, key = c.id](wxListEvent &e) {
            if (refreshing_)
              return;
            const bool activated =
                e.GetEventType() == wxEVT_LIST_ITEM_ACTIVATED;
            auto index = e.GetIndex();
            auto &ids = tableRows_[id][key];
            if (index < 0 || size_t(index) >= ids.size())
              return;
            auto row = ids[index];
            CallAfter([this, id, key, row, activated] {
              action([&] {
                if (closing_ || !host_.views().count(id))
                  return;
                if (!activated &&
                    std::any_of(host_.views().at(id).controls.begin(),
                                host_.views().at(id).controls.end(),
                                [&](const auto &c) {
                                  return c.id == key && c.selection == row;
                                }))
                  return;
                host_.takeOutputOpenRequest();
                if (host_.selectRow(id, key, row)) {
                  auto requested = host_.takeOutputOpenRequest();
                  refresh();
                  if (requested && pages_.count(requested)) {
                    showPane("output", true);
                    output_->SetSelection(
                        output_->FindTab(pages_.at(requested)));
                  }
                }
              });
            });
          };
          table->Bind(wxEVT_LIST_ITEM_SELECTED, select);
          if (v.factory == "journal.capture")
            table->Bind(wxEVT_LIST_ITEM_ACTIVATED, select);
        } else if (c.type == DODEV2_CHOICE) {
          s->Add(new wxStaticText(p, wxID_ANY, W(c.label)), 0, wxALL, 5);
          auto *choice = new wxChoice(p, wxID_ANY);
          std::istringstream opts(c.command);
          std::string item;
          while (std::getline(opts, item))
            choice->Append(W(item));
          choice->SetStringSelection(W(c.value));
          choices_[v.id][c.id] = choice;
          s->Add(choice, 0, wxALL | wxEXPAND, 5);
          choice->Bind(wxEVT_CHOICE,
                       [this, choice, id = v.id, k = c.id](wxCommandEvent &) {
                         syncInput(id, k, S(choice->GetStringSelection()));
                       });
        } else if (c.type == DODEV2_CHECKBOX) {
          auto *b = new wxCheckBox(p, wxID_ANY, W(c.label));
          b->SetValue(c.value == "true");
          checks_[v.id][c.id] = b;
          s->Add(b, 0, wxALL, 5);
          b->Bind(wxEVT_CHECKBOX,
                  [this, b, id = v.id, k = c.id](wxCommandEvent &) {
                    syncInput(id, k, b->GetValue() ? "true" : "false");
                  });
        } else if (c.type == DODEV2_COLOR) {
          if (!c.label.empty())
            s->Add(new wxStaticText(p, wxID_ANY, W(c.label)), 0, wxALL, 5);
          auto *b = new wxColourPickerCtrl(
              p, wxID_ANY, wxColour(W(c.value)), wxDefaultPosition,
              wxDefaultSize, wxCLRP_DEFAULT_STYLE | wxCLRP_USE_TEXTCTRL);
          s->Add(b, 0, wxALL, 5);
          b->Bind(wxEVT_COLOURPICKER_CHANGED, [this, id = v.id, k = c.id](
                                                  wxColourPickerEvent &e) {
            syncInput(id, k, S(e.GetColour().GetAsString(wxC2S_HTML_SYNTAX)));
          });
        }
      }
      if (auto *scroll = dynamic_cast<wxScrolledWindow *>(p)) {
        scroll->Layout();
        scroll->FitInside();
      }
      pages_[v.id] = p;
      reverse_[p] = v.id;
      rendered_[v.id] = v;
      theme(p);
      n->AddPage(p, W(v.title + (v.location == DODEV2_EDITOR
                                     ? " #" + std::to_string(v.id)
                                     : "")));
      if (v.location == DODEV2_EDITOR && !previous.count(v.id))
        newest = v.id;
      if (v.location == DODEV2_OUTPUT && !previous.count(v.id))
        newOutput = v.id;
      queueTheme(n);
    }
    auto focus = newest ? newest : prev;
    if (focus && pages_.count(focus)) {
      auto *p = pages_[focus];
      auto *n = static_cast<Tabs *>(p->GetParent());
      if (n->GetCurrentPage() != p)
        n->SetSelection(n->FindTab(p));
    } else if (selected && editor_->GetCurrentPage() != selected &&
               editor_->FindTab(selected) != wxNOT_FOUND)
      editor_->SetSelection(editor_->FindTab(selected));
    if (wsId && pages_.count(wsId) &&
        workspace_->GetCurrentPage() != pages_.at(wsId))
      workspace_->SetSelection(workspace_->FindTab(pages_.at(wsId)));
    if (newOutput && pages_.count(newOutput)) {
      showPane("output", true);
      output_->SetSelection(output_->FindTab(pages_.at(newOutput)));
    } else if (outId && pages_.count(outId) &&
               output_->GetCurrentPage() != pages_.at(outId))
      output_->SetSelection(output_->FindTab(pages_.at(outId)));
    refreshing_ = false;
    updateDocument();
  }
  void run(const std::string &cmd, Dodev2View v = 0) {
    action([&] {
      SlowOperation timing(home_ / "performance.log", "command:" + cmd);
      updateDocument();
      publishFileSelection();
      auto *e = active();
      host_.takeOutputOpenRequest();
      if (!host_.execute(cmd, v))
        warn("Plugin command failed: " + cmd);
      else
        applyDocument(e);
      auto requested = host_.takeOutputOpenRequest();
      refresh();
      if (cmd == "packager.selected" || cmd == "packager.folder") {
        for (auto &x : host_.views())
          if (x.second.factory == "packager.workspace" &&
              pages_.count(x.first)) {
            showWorkspaceTab(pages_.at(x.first));
            break;
          }
      }
      if (requested && pages_.count(requested)) {
        showPane("output", true);
        output_->SetSelection(output_->FindTab(pages_.at(requested)));
      }
    });
  }
  bool isLoaded(const std::string &id) {
    auto ids = host_.pluginIds();
    return std::find(ids.begin(), ids.end(), id) != ids.end();
  }
  std::vector<PluginCandidate> availablePlugins() {
    auto exe = F(wxStandardPaths::Get().GetExecutablePath()).parent_path();
    return pluginCandidates(config_, host_,
                            {home_ / "plugins-v2", exe / "plugins-v2",
                             exe.parent_path() / "plugins-v2",
                             exe.parent_path().parent_path() / "plugins-v2"});
  }
  bool togglePlugin(const PluginCandidate &p, bool enabled) {
    std::string error;
    if (!setPluginEnabled(host_, config_, p, enabled, error)) {
      warn(error);
      return false;
    }
    menus();
    refresh();
    saveCore();
    return true;
  }
  void restorePlugins() {
    auto errors = restoreEnabledPlugins(host_, config_);
    if (!errors.empty()) {
      std::string all =
          "Some enabled plugins could not be loaded and were unchecked:\n";
      for (auto &e : errors)
        all += e + "\n";
      warn(all);
      action([&] { saveCore(); });
    }
  }
  void managePlugins() { settings("Plugins"); }
  void loadPlugin() {
    wxFileDialog d(this, "Select trusted V2 plugin manifest", wxEmptyString,
                   "plugin.json", "Plugin manifest|plugin.json");
    if (d.ShowModal() != wxID_OK)
      return;
    auto manifest = fs::canonical(F(d.GetPath()));
    for (auto &c : discoverPlugins({manifest.parent_path()}))
      if (c.manifest == manifest) {
        togglePlugin(c, true);
        return;
      }
    warn("No compatible plugin manifest");
  }
  void unloadPlugin() { settings("Plugins"); }
  void settings(const std::string &initial = {}) {
    wxDialog d(this, wxID_ANY, "Settings", wxDefaultPosition, wxSize(850, 760),
               wxDEFAULT_DIALOG_STYLE | wxRESIZE_BORDER);
    auto *s = new wxBoxSizer(wxVERTICAL);
    auto *book = new Tabs(&d, false);
    s->Add(book, 1, wxALL | wxEXPAND, 6);
    CoreSettings draft = config_;
    auto page = [&](const char *title) {
      auto *p = new wxPanel(book);
      p->SetSizer(new wxBoxSizer(wxVERTICAL));
      book->AddPage(p, title);
      return p;
    };
    auto textField = [&](wxPanel *p, const char *label,
                         const std::string &value) {
      p->GetSizer()->Add(new wxStaticText(p, wxID_ANY, label), 0, wxALL, 4);
      auto *c = new wxTextCtrl(p, wxID_ANY, W(value));
      p->GetSizer()->Add(c, 0, wxEXPAND | wxALL, 4);
      return c;
    };
    auto check = [&](wxPanel *p, const char *label, bool value) {
      auto *c = new wxCheckBox(p, wxID_ANY, label);
      c->SetValue(value);
      p->GetSizer()->Add(c, 0, wxALL, 5);
      return c;
    };
    auto spin = [&](wxPanel *p, const char *label, int value, int low,
                    int high) {
      p->GetSizer()->Add(new wxStaticText(p, wxID_ANY, label), 0, wxALL, 4);
      auto *c =
          new wxSpinCtrl(p, wxID_ANY, wxEmptyString, wxDefaultPosition,
                         wxDefaultSize, wxSP_ARROW_KEYS, low, high, value);
      p->GetSizer()->Add(c, 0, wxALL, 4);
      return c;
    };
    auto *general = page("General");
    auto *local = check(general, "Prefer project-local workspace settings",
                        draft.localStorage);
    auto *appearance = page("Themes");
    wxArrayString themeNames;
    for (auto &pal : palettes)
      themeNames.Add(W(pal.name));
    auto *themeChoice = new wxChoice(appearance, wxID_ANY, wxDefaultPosition,
                                     wxDefaultSize, themeNames);
    themeChoice->SetStringSelection(W(draft.theme));
    appearance->GetSizer()->Add(themeChoice, 0, wxALL | wxEXPAND, 5);
    auto *ed = page("Editor");
    auto *font = textField(ed, "Font family", draft.font);
    auto *size = spin(ed, "Font size", draft.fontSize, 8, 48);
    auto *tab = spin(ed, "Tab width", draft.tabWidth, 1, 16);
    auto *tabs = check(ed, "Use tabs", draft.useTabs);
    auto *numbers = check(ed, "Line numbers", draft.lineNumbers);
    auto *wrap = check(ed, "Word wrap", draft.wrap);
    auto *syntax = page("Syntax Highlighting");
    auto *highlighting =
        check(syntax, "Enable syntax highlighting for all supported languages",
              draft.syntax);
    auto *syntaxPanel = new SyntaxSettingsPanel(
        syntax, draft.theme, draft.syntaxRules,
        wxFont(wxFontInfo(draft.fontSize).Family(wxFONTFAMILY_TELETYPE)));
    syntax->GetSizer()->Add(syntaxPanel, 1, wxEXPAND | wxALL, 4);
    themeChoice->Bind(wxEVT_CHOICE, [=](wxCommandEvent &) {
      syntaxPanel->setPreviewTheme(S(themeChoice->GetStringSelection()));
    });
    auto *term = page("Terminal");
    auto *shell = textField(
        term, "Shell (empty = default; Windows: cmd or pwsh)", draft.shell);
    auto *scroll = spin(term, "Scrollback lines", draft.scrollback, 100, 50000);
    wxArrayString profileNames;
    for (const auto &p : profiles(draft))
      profileNames.Add(W(p.name));
    term->GetSizer()->Add(
        new wxStaticText(term, wxID_ANY, "Default terminal profile"), 0, wxALL,
        4);
    auto *profileChoice = new wxChoice(term, wxID_ANY, wxDefaultPosition,
                                       wxDefaultSize, profileNames);
    if (!profileChoice->SetStringSelection(W(draft.defaultTerminalProfile)))
      profileChoice->SetSelection(0);
    term->GetSizer()->Add(profileChoice, 0, wxALL | wxEXPAND, 4);
    auto *keys = page("Keyboard Shortcuts");
    keys->GetSizer()->Add(
        new wxStaticText(
            keys, wxID_ANY,
            "Registered plugin shortcuts (read-only in this alpha)."),
        0, wxALL, 5);
    auto *keyList = new wxListCtrl(keys, wxID_ANY, wxDefaultPosition,
                                   wxDefaultSize, wxLC_REPORT);
    keyList->InsertColumn(0, "Command");
    keyList->InsertColumn(1, "Shortcut");
    long row = 0;
    for (auto &k : host_.shortcuts()) {
      keyList->InsertItem(row, W(k.command));
      keyList->SetItem(row++, 1, W(k.key));
    }
    keyList->SetColumnWidth(0, 200);
    keyList->SetColumnWidth(1, 150);
    keys->GetSizer()->Add(keyList, 1, wxALL | wxEXPAND, 5);
    auto *pluginPage = page("Plugins");
    auto *directory = textField(pluginPage, "Additional plugin directory",
                                config_.pluginDirectory);
    auto *dirs = new wxBoxSizer(wxHORIZONTAL);
    auto *browse = new wxButton(pluginPage, wxID_ANY, "Browse...");
    auto *rescan = new wxButton(pluginPage, wxID_ANY, "Rescan / Apply path");
    dirs->Add(browse, 0, wxALL, 4);
    dirs->Add(rescan, 0, wxALL, 4);
    pluginPage->GetSizer()->Add(dirs);
    auto *pluginList = new wxCheckListBox(pluginPage, wxID_ANY);
    pluginPage->GetSizer()->Add(pluginList, 1, wxEXPAND | wxALL, 5);
    pluginPage->GetSizer()->Add(
        new wxStaticText(pluginPage, wxID_ANY,
                         "Checked = loaded. Changes apply immediately and "
                         "persist. Load trusted plugins only."),
        0, wxALL, 5);
    std::vector<PluginCandidate> candidates;
    auto scan = [&] {
      candidates = availablePlugins();
      pluginList->Clear();
      for (auto &c : candidates) {
        auto index = pluginList->Append(
            W(c.name + " — " + pathToUtf8(c.manifest.parent_path())));
        pluginList->Check(index, isLoaded(c.id));
      }
      theme(pluginPage);
    };
    auto applyPath = [&] {
      auto v = S(directory->GetValue());
      if (!v.empty()) {
        auto path = pathFromUtf8(v);
        if (!fs::is_directory(path)) {
          warn("Plugin directory does not exist");
          return;
        }
        v = pathToUtf8(fs::canonical(path));
      }
      config_.pluginDirectory = v;
      directory->ChangeValue(W(v));
      saveCore();
      scan();
    };
    browse->Bind(wxEVT_BUTTON, [&](wxCommandEvent &) {
      wxDirDialog pick(&d, "Select plugin directory", directory->GetValue());
      if (pick.ShowModal() == wxID_OK) {
        directory->SetValue(pick.GetPath());
        action(applyPath);
      }
    });
    rescan->Bind(wxEVT_BUTTON, [&](wxCommandEvent &) { action(applyPath); });
    scan();
    std::map<std::string, wxPanel *> panels;
    std::vector<std::pair<Setting, std::function<std::string()>>> reads;
    auto rebuildSettings = [&] {
      std::map<std::pair<std::string, std::string>, std::string> pending;
      for (auto &x : reads)
        if (isLoaded(x.first.owner))
          pending[{x.first.owner, x.first.id}] = x.second();
      reads.clear();
      for (auto &item : panels) {
        int i = wxNOT_FOUND;
        for (size_t j = 0; j < book->GetPageCount(); ++j)
          if (book->GetPage(j) == item.second) {
            i = int(j);
            break;
          }
        if (i != wxNOT_FOUND)
          book->DeletePage(i);
      }
      panels.clear();
      for (auto x : host_.settings()) {
        if (pending.count({x.owner, x.id}))
          x.value = pending.at({x.owner, x.id});
        auto *&p = panels[x.owner];
        if (!p) {
          auto *scrollPage = new wxScrolledWindow(
              book, wxID_ANY, wxDefaultPosition, wxDefaultSize, wxVSCROLL);
          scrollPage->SetScrollRate(0, 12);
          p = scrollPage;
          p->SetSizer(new wxBoxSizer(wxVERTICAL));
          book->AddPage(p, W(x.owner));
        }
        auto *l = p->GetSizer();
        if (x.type == "bool") {
          auto *c = new wxCheckBox(p, wxID_ANY, W(x.label));
          c->SetValue(x.value == "true");
          l->Add(c, 0, wxALL, 6);
          reads.push_back(
              {x, [c] { return c->GetValue() ? "true" : "false"; }});
        } else if (x.type == "color") {
          l->Add(new wxStaticText(p, wxID_ANY, W(x.label)), 0, wxALL, 6);
          auto *c = new wxColourPickerCtrl(
              p, wxID_ANY, wxColour(W(x.value)), wxDefaultPosition,
              wxDefaultSize, wxCLRP_DEFAULT_STYLE | wxCLRP_USE_TEXTCTRL);
          l->Add(c, 0, wxALL | wxEXPAND, 6);
          reads.push_back({x, [c] {
                             return S(
                                 c->GetColour().GetAsString(wxC2S_HTML_SYNTAX));
                           }});
        } else {
          l->Add(new wxStaticText(p, wxID_ANY, W(x.label)), 0, wxALL, 6);
          auto *c = new wxTextCtrl(p, wxID_ANY, W(x.value));
          l->Add(c, 0, wxALL | wxEXPAND, 6);
          reads.push_back({x, [c] { return S(c->GetValue()); }});
        }
      }
      for (auto &page : panels) {
        page.second->Layout();
        if (auto *scrollPage = dynamic_cast<wxScrolledWindow *>(page.second))
          scrollPage->FitInside();
      }
      theme(book);
    };
    rebuildSettings();
    pluginList->Bind(wxEVT_CHECKLISTBOX, [&](wxCommandEvent &e) {
      auto i = e.GetInt();
      if (i < 0 || size_t(i) >= candidates.size())
        return;
      auto c = candidates[i];
      action([&] { togglePlugin(c, pluginList->IsChecked(i)); });
      scan();
      rebuildSettings();
      keyList->DeleteAllItems();
      long r = 0;
      for (auto &k : host_.shortcuts()) {
        keyList->InsertItem(r, W(k.command));
        keyList->SetItem(r++, 1, W(k.key));
      }
    });
    if (initial == "Plugins")
      for (size_t j = 0; j < book->GetPageCount(); ++j)
        if (book->GetPage(j) == pluginPage) {
          book->SetSelection(j);
          break;
        }
    s->Add(d.CreateStdDialogButtonSizer(wxOK | wxCANCEL), 0, wxALL | wxEXPAND,
           6);
    d.SetSizer(s);
    theme(&d);
    if (d.ShowModal() == wxID_OK) {
      draft.localStorage = local->GetValue();
      draft.theme = S(themeChoice->GetStringSelection());
      draft.font = S(font->GetValue());
      draft.fontSize = size->GetValue();
      draft.tabWidth = tab->GetValue();
      draft.useTabs = tabs->GetValue();
      draft.lineNumbers = numbers->GetValue();
      draft.wrap = wrap->GetValue();
      draft.syntax = highlighting->GetValue();
      draft.shell = S(shell->GetValue());
      draft.defaultTerminalProfile = S(profileChoice->GetStringSelection());
      draft.scrollback = scroll->GetValue();
      draft.syntaxRules = syntaxPanel->value();
      draft.pluginDirectory = config_.pluginDirectory;
      draft.enabledPlugins = config_.enabledPlugins;
      draft.recentFiles = config_.recentFiles;
      draft.recentFolders = config_.recentFolders;
      draft.save(home_ / "settings.json");
      config_ = draft;
      host_.selectTheme(config_.theme);
      for (auto &x : reads)
        if (!host_.setSetting(x.first.owner, x.first.id, x.second()))
          warn("Invalid or unwritable setting: " + x.first.id);
      theme(this);
      refresh();
    }
  }
  void menus() {
    paletteCommands_.clear();
    auto *bar = new wxMenuBar;
    std::map<std::string, wxMenu *> m;
    for (auto name :
         {"File", "Go", "Edit", "Selection", "Terminal", "Run", "Tools", "View",
          "Plugins", "Settings", "Help", "About"}) {
      auto *menu = new wxMenu;
      m[name] = menu;
      bar->Append(menu, W(name));
    }
    auto add = [&](wxMenu *menu, const wxString &title,
                   std::function<void()> cb) {
      auto id = wxWindow::NewControlId();
      menu->Append(id, title);
      paletteCommands_.push_back({S(title.BeforeFirst('\t')), cb});
      menu->Bind(wxEVT_MENU, [this, cb](wxCommandEvent &) { action(cb); }, id);
      return id;
    };
    add(m["File"], "New File\tCtrl+N", [this] { newFile(); });
    add(m["File"], "Open File\tCtrl+O", [this] { openFile(); });
    add(m["File"], "Open Folder", [this] { changeFolder(false); });
    add(m["File"], "Close Folder", [this] { changeFolder(true); });
    addRecentMenus(m["File"]);
    m["File"]->AppendSeparator();
    add(m["File"], "Save current\tCtrl+S", [this] { save(active()); });
    add(m["File"], "Save All", [this] {
      for (auto &d : docs_)
        if (!save(d.first))
          break;
    });
    add(m["File"], "Close Tab\tCtrl+W", [this] { closeTab(); });
    m["File"]->AppendSeparator();
    add(m["Go"], "Quick Open...\tCtrl+P", [this] { quickFile(); });
    add(m["Go"], "Next Editor Tab\tCtrl+Tab", [this] {
      if (editor_->GetPageCount())
        editor_->AdvanceSelection(true);
    });
    add(m["Go"], "Previous Editor Tab\tCtrl+Shift+Tab", [this] {
      if (editor_->GetPageCount())
        editor_->AdvanceSelection(false);
    });
    add(m["Go"], "Go to Line...\tCtrl+G", [this] { goLine(); });
    add(m["View"], "Command Palette...\tCtrl+Shift+P",
        [this] { commandPalette(); });
    add(m["Edit"], "Find...\tCtrl+F", [this] { findDocument(); });
    add(m["Edit"], "Find in Files...\tCtrl+Shift+F", [this] { focusSearch(); });
    add(m["Edit"], "Undo\tCtrl+Z", [this] {
      if (auto *e = active())
        e->Undo();
    });
    add(m["Edit"], "Redo\tCtrl+Y", [this] {
      if (auto *e = active())
        e->Redo();
    });
    add(m["Edit"], "Copy\tCtrl+C", [this] {
      if (wxWindow::FindFocus() == files_)
        copyFiles(false);
      else if (auto *e = active())
        e->Copy();
    });
    add(m["Edit"], "Cut\tCtrl+X", [this] {
      if (wxWindow::FindFocus() == files_)
        copyFiles(true);
      else if (auto *e = active())
        e->Cut();
    });
    add(m["Edit"], "Paste\tCtrl+V", [this] {
      if (wxWindow::FindFocus() == files_)
        pasteFiles();
      else if (auto *e = active())
        e->Paste();
    });
    add(m["Selection"], "Select All\tCtrl+A", [this] {
      if (auto *e = active())
        e->SelectAll();
    });
    add(m["Terminal"], "New Terminal\tCtrl+Shift+`", [this] { newTerminal(); });
    add(m["Terminal"], "New Terminal with Profile...",
        [this] { chooseTerminalProfile(); });
    add(m["Terminal"], "Select Default Profile...",
        [this] { chooseTerminalProfile(true); });
    add(m["Terminal"], "Export Output...", [this] {
      if (auto *t = selectedTerminal())
        t->exportOutput();
    });
    add(m["Terminal"], "Focus Terminal", [this] {
      showPane("output", true);
      if (auto *t = selectedTerminal())
        t->widget->SetFocus();
      else if (!terminals_.empty()) {
        auto *t = terminals_.back();
        output_->SetSelection(output_->FindTab(t));
        t->widget->SetFocus();
      } else
        newTerminal();
    });
    add(m["Terminal"], "Interrupt Terminal", [this] {
      if (auto *t = selectedTerminal())
        t->session.interrupt();
    });
    add(m["Terminal"], "Clear Terminal", [this] {
      if (auto *t = selectedTerminal()) {
        t->screen.clear();
        t->widget->Refresh();
      }
    });
    add(m["Terminal"], "Restart Terminal", [this] {
      if (auto *t = selectedTerminal()) {
        t->restart();
      }
    });
    add(m["Terminal"], "Kill Terminal",
        [this] { closeTerminal(selectedTerminal()); });
    add(m["View"], "Toggle Workspace", [this] { togglePane("workspace"); });
    add(m["View"], "Toggle Output", [this] { togglePane("output"); });
    add(m["View"], "Detach Workspace", [this] {
      docking_.GetPane("workspace").Float().Show();
      docking_.Update();
      theme(this);
    });
    add(m["View"], "Detach Output", [this] {
      docking_.GetPane("output").Float().Show();
      docking_.Update();
      theme(this);
    });
    add(m["View"], "Reset Layout", [this] { resetLayout(); });
    add(m["View"], "Reapply Theme", [this] {
      nativeThemeName_.clear();
      theme(this);
    });
    add(m["View"], "Files", [this] { showWorkspaceTab(files_); });
    add(m["View"], "Search", [this] { focusSearch(); });
    add(m["View"], "Select Plugin Workspace Tab...",
        [this] { selectWorkspaceTab(); });
    add(m["View"], "Refresh Files", [this] { resetFiles(); });
    add(m["Settings"], "Select theme...", [this] { chooseTheme(); });
    add(m["Settings"], "Settings...", [this] { settings(); });
    add(m["Plugins"], "Manage installed plugins...",
        [this] { managePlugins(); });
    add(m["Plugins"], "Load V2 plugin...", [this] { loadPlugin(); });
    add(m["Plugins"], "Unload V2 plugin...", [this] { unloadPlugin(); });
    add(m["Help"], "Documentation",
        [] { wxLaunchDefaultBrowser("https://simpletransaction.com/editor"); });
    add(m["About"], "About DoDevEditor", [this] {
      wxMessageBox("DoDevEditor 6.0 alpha.18 — SDK V2 foundation", "About",
                   wxOK, this);
    });
    std::map<std::string, std::string> last;
    for (auto &v : host_.menus()) {
      if (!m.count(v.location))
        continue;
      auto *menu = m[v.location];
      if (v.location == "Tools" && last.count(v.location) &&
          last[v.location] != v.owner)
        menu->AppendSeparator();
      last[v.location] = v.owner;
      auto title = W(host_.commands().at(v.command).title);
      for (auto &k : host_.shortcuts())
        if (k.command == v.command) {
          title += wxString("\t") + W(k.key);
          break;
        }
      add(menu, title, [this, cmd = v.command] { run(cmd); });
    }
    m["File"]->AppendSeparator();
    add(m["File"], "Exit", [this] { Close(); });
    auto *old = GetMenuBar();
    SetMenuBar(bar);
    if (old && old != bar)
      delete old;
    bar->SetBackgroundColour(color("panel.background"));
    bar->SetForegroundColour(color("panel.foreground"));
  }

public:
  void openStartup(const std::vector<std::string> &args) {
    action([&] {
      auto target = startupPath(args);
      if (target.path.empty())
        return;
      if (target.folder)
        changeFolder(false, target.path, true);
      else
        openFile(target.path);
    });
  }
  ~Frame() override {
    closing_ = true;
    if (filterInstalled_)
      wxEvtHandler::RemoveFilter(this);
    if (searchJob_)
      searchJob_->cancelled = true;
    if (indexJob_)
      indexJob_->cancelled = true;
    for (auto *t : terminals_)
      t->session.requestClose();
    if (dockReady_)
      docking_.UnInit();
  }
  Frame()
      : wxFrame(nullptr, wxID_ANY, "DoDevEditor 6.0 Alpha 16",
                wxDefaultPosition, wxSize(1100, 700)) {
    wxInitAllImageHandlers();
    try {
      config_ = CoreSettings::load(home_ / "settings.json");
      host_.selectTheme(config_.theme);
    } catch (const std::exception &e) {
      warn(e.what());
    }
    nativePalette(host_.roles());
    nativeThemeName_ = host_.themeName();
    CreateStatusBar();
    workspace_ = new Tabs(this, false, true);
    editor_ = new Tabs(this);
    output_ = new Tabs(this);
    files_ = new wxTreeCtrl(workspace_, wxID_ANY, wxDefaultPosition,
                            wxDefaultSize, wxTR_DEFAULT_STYLE | wxTR_MULTIPLE);
    workspace_->AddPage(files_, "Files");
    createSearch();
    resetFiles();
    for (auto *n : {workspace_, editor_, output_})
      bindTabs(n);
    docking_.SetManagedWindow(this);
    applyDockArt(docking_, color("window.background"),
                 color("panel.background"), color("button.background"),
                 color("panel.foreground"));
    docking_.AddPane(editor_, wxAuiPaneInfo().Name("editor").CenterPane());
    docking_.AddPane(workspace_, wxAuiPaneInfo()
                                     .Name("workspace")
                                     .Caption("Workspace")
                                     .Left()
                                     .BestSize(280, 500)
                                     .MinSize(140, 100)
                                     .Floatable()
                                     .Movable()
                                     .CloseButton(true)
                                     .DestroyOnClose(false));
    docking_.AddPane(output_, wxAuiPaneInfo()
                                  .Name("output")
                                  .Caption("Output")
                                  .Bottom()
                                  .BestSize(600, 200)
                                  .MinSize(140, 80)
                                  .Floatable()
                                  .Movable()
                                  .CloseButton(true)
                                  .DestroyOnClose(false));
    dockReady_ = true;
    docking_.Update();
    files_->Bind(wxEVT_TREE_ITEM_EXPANDING, [this](wxTreeEvent &e) {
      populateFiles(e.GetItem());
      e.Skip();
    });
    files_->Bind(wxEVT_TREE_ITEM_ACTIVATED, [this](wxTreeEvent &e) {
      action([&] {
        auto i = fileNodes_.find(e.GetItem().GetID());
        if (i == fileNodes_.end())
          return;
        auto entries = workspaceEntries(root_, i->second.parent_path());
        for (auto &entry : entries)
          if (entry.path == i->second && !entry.directory) {
            openFile(entry.path);
            break;
          }
      });
    });
    files_->Bind(wxEVT_TREE_ITEM_MENU, [this](wxTreeEvent &e) {
      auto i = fileNodes_.find(e.GetItem().GetID());
      if (i == fileNodes_.end())
        return;
      auto path = i->second;
      if (!files_->IsSelected(e.GetItem())) {
        files_->UnselectAll();
        files_->SelectItem(e.GetItem());
      }
      wxMenu m;
      auto add = [&](const wxString &title, std::function<void()> cb) {
        auto id = wxWindow::NewControlId();
        m.Append(id, title);
        m.Bind(wxEVT_MENU, [this, cb](wxCommandEvent &) { action(cb); }, id);
      };
      if (fs::is_regular_file(path))
        add("Open", [=] { openFile(path); });
      add("Copy Path", [=] { copyText(pathToUtf8(path)); });
      add("Copy", [this] { copyFiles(false); });
      add("Cut", [this] { copyFiles(true); });
      add("Paste", [this, path] { pasteFiles(path); });
      add("Delete", [this] { deleteFiles(); });
      if (host_.commands().count("packager.selected"))
        add("Package selected items...", [this] { run("packager.selected"); });
      if (host_.commands().count("packager.folder"))
        add("Package workspace folder...", [this] { run("packager.folder"); });
      add("Refresh Files", [this] { resetFiles(); });
      files_->PopupMenu(&m);
    });
    files_->Bind(wxEVT_KEY_DOWN, [this](wxKeyEvent &e) {
      auto key = e.GetKeyCode();
      if (key == WXK_DELETE) {
        action([&] { deleteFiles(); });
        return;
      }
      if (e.ControlDown() && (key == 'C' || key == 'X' || key == 'V')) {
        action([&] {
          if (key == 'V')
            pasteFiles();
          else
            copyFiles(key == 'X');
        });
        return;
      }
      e.Skip();
    });
    editor_->Bind(wxEVT_AUINOTEBOOK_PAGE_CHANGED,
                  [this](wxAuiNotebookEvent &e) {
                    if (!refreshing_)
                      updateDocument();
                    e.Skip();
                  });
    Bind(wxEVT_CLOSE_WINDOW, [this](wxCloseEvent &e) {
      if (e.CanVeto() && !confirmAll()) {
        e.Veto();
        return;
      }
      closing_ = true;
      timer_.Stop();
      if (searchJob_)
        searchJob_->cancelled = true;
      if (indexJob_)
        indexJob_->cancelled = true;
      closeTerminals();
      if (dockReady_) {
        docking_.UnInit();
        dockReady_ = false;
      }
      Destroy();
    });
    Bind(
        wxEVT_TIMER,
        [this](wxTimerEvent &) {
          if (!closing_)
            pollJobs();
        },
        timer_.GetId());
    timer_.Start(30);
    menus();
    refresh();
    theme(this);
    wxEvtHandler::AddFilter(this);
    filterInstalled_ = true;
    CallAfter([this] {
      if (!closing_) {
        SetStatusText("Restoring enabled plugins...");
        restorePlugins();
        menus();
        refresh();
        theme(this);
        SetStatusText("");
      }
    });
  }
};
class App : public wxApp {
public:
  bool OnInit() override {
    std::vector<std::string> paths;
    for (int i = 1; i < argc; ++i)
      paths.push_back(S(wxString(argv[i])));
    auto *f = new Frame;
    f->Show();
    f->CallAfter([f, paths] { f->openStartup(paths); });
    return true;
  }
};
} // namespace
wxIMPLEMENT_APP(App);
