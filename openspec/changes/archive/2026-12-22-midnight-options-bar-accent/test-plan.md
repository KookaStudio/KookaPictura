# Test Plan

| Scenario | Steps | Expected result | Coverage |
| --- | --- | --- | --- |
| `ds_midnight_options_bar` | Resolve Midnight, Dark, and Light tokens at the default level and inspect the `QToolBar#optionsBar` stylesheet declaration. | Midnight's `surface-options-bar` is darker blue than its `surface`, `border-options-bar` is hot pink, the rule uses both tokens with a 1 px bottom border, and Dark/Light keep their existing options-bar values. | `tst_design_system::midnightFamilyTokensAreConsistent`, `tst_theme_apply::midnightRestoresAtStartup` |
| `ds_midnight_options_bar_levels` | Loop Midnight brightness levels, compare the options-bar tokens with each other and the panel surface, and check the regenerated stylesheet rule. | Both tokens shift with the level, stay distinct, and appear in the `QToolBar#optionsBar` rule at every level. | `tst_design_system::midnightFamilyTokensAreConsistent` |
