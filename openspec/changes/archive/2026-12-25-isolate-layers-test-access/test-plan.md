| Scenario | Steps | Expected result | Coverage |
| --- | --- | --- | --- |
| Production header stays clean | Scan layers_panel.h for ForTest. | Any match fails the check. | `pictura-app::layers_panel_keeps_test_hooks_out_of_production_header` |
| Tests operate on the live panel | Toggle a row through its gutter and inspect visibility and selection. | Visibility changes without selecting the row. | `tst_layers_panel::gutterClickTogglesWithoutSelecting` |
