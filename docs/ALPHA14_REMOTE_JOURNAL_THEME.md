# Alpha 14 — Theme stability and Remote Journal

## Theme changes
- `DoDevEditor/src/WxV2Theme.h`: a notebook installs its custom AUI tab-art provider once. The existing provider and its clones share a mutable palette; switching colors does not replace the provider or reset the notebook's tab geometry. On GTK3 the installed CSS provider is updated in place after validating the stylesheet.
- `DoDevEditor/src/Main.cpp`: frame updates are frozen during full theme application and thawed via RAII. Unchanged window colors and unchanged notebook selections are not reapplied. Existing plugin controls are updated in place where possible, including tables, text fields, choices and checkboxes.
- `DoDevEditor/tests/test_native_theme.cpp`: checks notebook selection, page identity and art-provider identity across all palettes. This test requires wxWidgets and a graphical display.

## Remote Journal
One permanent **Remote Journal** workspace tab contains SSH configuration, workspace profile management and the complete saved filter list/editor actions. The old `journal.filters.open` command is retained as an alias; it opens the unified workspace view. Existing workspace `profile.json` and `filters.json` are reused; passwords remain excluded from profile storage.

Each SSH connection opens its own editor capture:

1. Single-line, read-only connection state (target, SSH status, received/dropped/matching counts).
2. Payload Find/Regex, application ID or process name, and inclusive From/To UTC fields. The quick filters combine with AND and are applied automatically at the next UI poll (~350 ms), or immediately with Apply filters. Clear filters resets only the quick filters; saved rules and markers are unchanged. Invalid regex or dates retain the last valid quick filter and display an error. Case-insensitive matching is the default. UTC accepts `YYYY-MM-DD` or `YYYY-MM-DD HH:MM:SS[.ffffff]` (also ISO T/Z).
3. Refresh, Disconnect and the journal table; capture updates automatically when new records or status arrive. The UI shows the last 5,000 matching rows; exports use the existing bounded capture buffer, not only those displayed rows. Saved positive/negative rules and markers still apply.
4. Export to text/SQLite as before.

Selecting a record opens **Journal Payload #<capture-id>** in Output, beside terminal tabs. Its read-only content is the selected record's MESSAGE only; the same output view is reused when the selection changes. Separate captures have separate output views. Closing a payload tab allows it to be recreated on selecting/activating a row. Closing its capture also closes that payload view. Disconnecting leaves captured records available for inspection/export.

## SDK and host
The V2 ABI retains its version and existing field offsets; new trailing optional `focus_output` and `link_output` functions are size-checked. `DODEV2_STATUS_FIELD` is a new single-line read-only control. `ui.tick` is a UI-thread event dispatched by the host at ~350 ms; plugins must keep handlers short. Linked child output views follow the parent editor lifecycle. Existing background job support checks the original field boundary rather than requiring the new struct size. Rebuild the editor and Remote Journal together.

## Verification
The headless integration fixture exercises merged workspace, saved rule CRUD, SSH password handoff, automatic polling, quick filters (literal/regex/App ID/UTC), invalid pattern handling, per-connection payload isolation, reuse, output close/reopen and capture cleanup. Native GUI test is supplied but needs wxWidgets development dependencies and a display. The fixture is not a real remote SSH connection.
