# Test plan

| Scenario | Steps | Expected | Coverage |
|---|---|---|---|
| `cp_rgb_fields_edit_active` | Construct a Color panel over a fresh ColorState, set R, G, and B to 143, 19, and 19, then activate the background swatch and change G to 204. | The active foreground becomes 143/19/19 with hex `8F1313`, then the background becomes 255/204/255 with hex `FFCCFF` while the foreground stays unchanged. | `tst_color_picker::colorPanelRgbFieldsEditActiveSwatch` |
| `cp_hex_field_edits_active` | Enter `#aabbcc` and `0xAABBCC`, then `#123` followed by commit, then an invalid `#12` followed by commit. | Six-digit values apply live and canonicalize; `#123` applies as `112233` on commit; invalid input leaves the colour at `112233` and restores the field text. | `tst_color_picker::colorPanelHexFieldEditsActiveSwatch` |
| `cp_fields_follow_state` | Change the shared foreground colour externally, switch to the background swatch, and change the background externally. | Hex and RGB fields always show the active foreground or background colour. | `tst_color_picker::colorPanelFieldsFollowState` |
