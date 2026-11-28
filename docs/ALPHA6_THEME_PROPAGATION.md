# DoDevEditor 6.0.0-alpha.6 — AUI theme propagation

## Root cause

Alpha 5 assigned a custom tab art provider and changed colours on the main
`wxAuiManager`. In wxWidgets 3.2.6 every `wxAuiNotebook` also owns a separate
manager (`m_mgr`). That manager paints the empty notebook surface and internal
layout, not just tab captions. Floating AUI frames have their own managers and
clone art providers from their owner. Styling only the outer manager therefore
left native gray surfaces, particularly when Output contained no tabs.

## Implementation

* `V2Tabs::applyPalette()` themes its internal manager and its own tab art,
  including Settings, Workspace, Editor and Output. It does not reconstruct
  pages on a theme change. The custom `V2DockArt` clone preserves the concrete
  provider, prevents OS colour-change events from resetting it, and paints
  background, borders and sashes with explicit application colours. Tab arrows,
  tab close controls and strip backgrounds use the current palette.
* `Frame::theme()` also themes native floating managers, recursively styles
  application-managed child controls and refreshes the main docking frame. A
  coalesced create/show/system-colour event filter schedules safe late theming
  with weak window references. It does not rebuild the UI on every paint or
  timer tick. Newly registered plugin panels are themed before insertion.
* GTK3 CSS is installed before child controls are constructed, with rules for
  empty containers, text, buttons, list/tree controls, notebook surfaces,
  scrollbars and selection states. Background images, shadows and transitions
  are disabled on these surfaces to avoid leaking system-theme gradients or
  stale colours. The generated CSS is process-local, not a desktop theme change.
  A new provider replaces the previous one only after successful parsing.
* **View > Reapply Theme** reapplies the active palette to existing controls.
  The title bar and About identify Alpha 6 to help distinguish it from an old
  installed executable.

## Build

On Arch/CachyOS, GTK3 native styling requires `gtk3` and `pkgconf`, in addition to
`wxwidgets-gtk3` or a custom wxWidgets GTK3 installation. CMake requires the
GTK3 development package when it identifies a GTK3 build. Configure should
report `[theme] Native GTK3 CSS: ENABLED (required for GTK3)`.

```
./build.sh --jobs 8 --build-dir build-alpha6
./build-alpha6/DoDevEditor/DoDevEditorV2
```

For a custom installation, pass
`-- -DwxWidgets_CONFIG_EXECUTABLE=/usr/local/bin/wx-config` to the build script.

## Tests

The headless `v2_theme_css` test checks all 28 palettes, semantic foreground /
background contrast and CSS rule coverage. An optional GTK3 runtime test
requires Python 3, GTK3 runtime libraries and a display. It parses every actual
generated stylesheet and queries actual foreground/background values on seven
GTK native widget types:

```
xvfb-run -a python3 DoDevEditor/tests/test_gtk_theme.py \
  build-alpha6/DoDevEditor/test_v2_theme_css
```

The native GUI test compiles with GUI/test builds and is opt-in for CTest
because it needs a graphical display. It exercises empty notebooks, cloned dock
art, an actual floating workspace, and sampled background/sash pixels from the
art providers, including system colour-change handling:

```
cmake -S . -B build-alpha6 -DDODEV_RUN_GUI_TESTS=ON
cmake --build build-alpha6 --target test_v2_native_theme -j 8
xvfb-run -a ctest --test-dir build-alpha6 -R '^v2_native_theme$' --output-on-failure
```

## Manual desktop checks

1. Select Midnight, Nord Night, and GitHub Light. Check empty Workspace/Output
   surfaces, sashes, tabs, notebook scroll buttons, settings and file tree.
2. Load a plugin, create its editor and output views, and open a terminal.
   Verify the palette is applied without plugin-specific styling.
3. Detach Workspace and Output using View, change theme while floating, then
   dock them again. Hide/show them and close all terminal tabs. No app-owned
   empty surfaces should fall back to the OS palette.
4. Check that selection, editable controls, table headers, and menus remain
   legible after each theme change. Use View > Reapply Theme for diagnosis.

## Verification limits

The Linux headless suite passes (16 tests), and the GTK3 runtime stylesheet
check passes for all 28 palettes and seven widget types under Xvfb. The actual
wxWidgets GUI and optional native drawing test could not be compiled here
because wx development libraries are absent. Native Windows and macOS control
appearance is not verified; OS-owned window decorations, system file dialogs,
and controls with platform-owned rendering may still retain system appearance.
The V2 ABI is unchanged; existing plugins and theme choices are retained.
