# Test Plan

| Scenario | Steps | Expected | Coverage |
|---|---|---|---|
| `m42_widgetmenu` | Switch between Layers and Channels and inspect the header button, the menu rows, the Layers options, and the close controls | The active widget owns the menu, non-implemented commands remain disabled, and close controls and Panel Options retain their behavior | `tst_command_tree::widgetmenuButton`, `tst_layers_panel::panelOptionsFlags` |
| `panel_menu_inventory` | Compare the fixed menu rows and separators with the existing panel table and the panel-specific specs | The migrated inventory preserves order, grouping, submenu membership, and later panel-specific requirements | manual: the existing Qt suite covers representative panels, while full correspondence across the written inventory needs review |
| A nested node resolves by path [unit: path_resolve_nested; m39_tree] | Resolve a nested path and compare it with the document's bottom-first child arrays | The path selects the same nested layer | `pictura-render::path_resolve_nested` |
| `m39_tree` | Project a tree with a group, two children, and flat layers | The projection emits rows depth-first and topmost-first | `pictura-render::flatten_rows_is_topmost_first` |
| An out-of-range path is refused [unit: path_resolve_rejects] | Resolve a path with an out-of-range segment | The path is refused | `pictura-render::path_resolve_rejects` |
| `layer_path_grammar` | Resolve paths with empty segments, signs, whitespace, non-digits, and leading zeros | Invalid paths are rejected by both read and mutable lookup | `pictura-render::path_resolve_rejects` |
