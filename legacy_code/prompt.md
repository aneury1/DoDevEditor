
DoDevEditor provide a simple text editor with HighLight syntax contains a plugin architecture, basically provide the 
essentials for editor usage. bellow is editor architecture

Editor Architecture
- the Editor Tabs, it contains the Editor essence, in this part we can have the text editor, text viewer
- the editor contains Workspace which is usually the part where is panel where we can set some options and information for 
  the user take action immediatly by toggle and so on.
- the output is where proccessing from plugins, logs and so on takes place, for example terminal input and output
- the menu contains general menu for editor it contains at least File, Go, Edit, Selection, Terminal, Run, Tools, View, Plugins, Settings, Help, About
  Description of basic menus entries bellow:
    File contains
       New File,
       Open File,
       Open Folder,
       Close Folder,
       Separator
       Save current,
       Save All,
       Separator
       <Plugins custom Settings>
       Separator
       Exit
     Go
       all options clone from VSCode
     Edit
       All Option Clone from VSCode 
     Selection 
       All Option Clone from VSCode 
     Terminal
       All Option Clone From Vscode
     Run 
        All Option Clone from VSCode 
     Tools
       current Tools, means if there are plugins loaded, this is added by plugin every plugin at the end provide a separtor.
    View 
       All Option Clone from VSCode, Source insight or other editor popular.
    PLugins
       Base On plugins Direction
    SEttings
       theme,allow select themes, Create Themes, Edit Themes...
       plugins Allow load or unload themes on the fly as current
       Editor current options
       Syntax High light it is copied from Source Insight
       keyboard Shortcuts current implementation plus new changes. 
    Help Provide Open Browser to simpletransaction.com/editor
    About info about editor.

we have a current implementation DoDevEditor, the things I want to fix is the archictecture, all the current plugins has not place on the editor
all current plugins must be outside of the editor as its, basically as editor offer an architecture for GUI and usage plugins must provide optional callback for 
the next and provide action(Current plugins must be migrate for this) 
 - WorkSpace tab creation
 - Menu entry creation 
 - Settings entry Creation
 - Editor Creation Visualtion could be text but could be other type of visualiztion(Render Image, show hex bytes, show to panel filemanager differents, websocket chat...)
 - Output Creation
 - keyboard Shortcut creation

for Theme we can current Themes but Add new themes and take every child accept it, for make there is a constrast between text and background, textcolor background, fonts and so on.
if color must be set a color picker or text for hex value could use.

in addition of this settings could be local in folder if the user accept or keeped on general folder on home dir from user .dodev folder as subfolder for folder selection
json and sqlite format are the one selected. 


in addition this metadata is available for plugins and for plugin and editor development there must be a API that is common. 



I would consider the architecture successful when:
- DoDevEditor compiles and runs without any plugin source directories.
- Removing a plugin does not affect the editor or unrelated extensions.
- Every plugin compiles independently using only the public SDK and its own dependencies.
- Plugins create their menus, settings, views and shortcuts dynamically.
- Plugins can be unloaded safely at runtime.
- All application-managed graphical controls inherit the active theme.
- Editor and plugins consume the same metadata, storage, commands and event contracts.
- Adding a new plugin requires zero modifications to the editor core.