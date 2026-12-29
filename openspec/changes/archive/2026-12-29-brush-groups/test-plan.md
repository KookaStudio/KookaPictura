# Test plan

| Scenario | Steps | Expected | Coverage |
|---|---|---|---|
| The cog menu and New Brush dialog create a preset | Create a preset with the `+` button and paint with it. | The library, grid, and document change. | `tst_extended_brush_tips::pickerMenuAndNewBrushDialog` |
| Rename, delete, and search update the grid | Rename, delete, and search for a saved preset. | The library and grid follow. | `tst_extended_brush_tips::pickerRenameDeleteAndSearch` |
| Unsupported library entries are not enabled no-ops | Open the cog menu. | Unsupported entries are disabled; New Brush Group… is not. | `tst_extended_brush_tips::pickerMenuAndNewBrushDialog` |
| `bpp_sections` | Open the picker with the default library. | Four families hold all brushes; each header has its own row. | `tst_brush_picker_sections::builtInsListInFamilies`, `tst_brush_picker_sections::headersKeepTheirOwnRow` |
| `bpp_section_import` | Import a generated `.abr`, save the set, and read it back. | The file name is a section before and after the save. | `tst_brush_picker_sections::importedFileNamesItsSection` |
| `bpp_section_collapse` | Click a header twice, searching in between. | Its brushes hide, a search finds them, and they return. | `tst_brush_picker_sections::headerClickCollapses` |
| `bpp_search_default` | Open the picker and type a brush name, then a section name. | The field is visible; only matches are listed. | `tst_brush_picker_sections::searchShowsByDefaultAndFinds` |
| `bpg_create` | Click a brush, Ctrl+click another, and use New Brush Group…. | A last section holds both; the current brush and a saved copy agree. | `tst_brush_picker_sections::newGroupTakesTheSelection` |
| `bpg_rename` | Collapse General Brushes and rename it. | It stays first and collapsed, with the same brushes. | `tst_brush_picker_sections::renamedGroupKeepsItsPlace` |
| `bpg_taken` | Rename a group to another group's name in lower case. | One warning; nothing changes. | `tst_brush_picker_sections::takenGroupNameIsRefused` |
| `bpg_move_brush` | Move Chalk 23 to Wet Media and back from its context menu. | It is last in each group; the headers do not change. | `tst_brush_picker_sections::brushesMoveBetweenGroups` |
| `bpg_move_group` | Move General Brushes down, save, and move it up. | The two groups swap, also in the saved copy, and swap back. | `tst_brush_picker_sections::groupsMove` |
| `bpg_drag` | Drop two brushes, then a header, on other sections. | The brushes and the group move there. | `tst_brush_picker_sections::dropsMoveBrushesAndGroups` |
| `bpg_append` | Move a group and append the default brushes. | The order stays; each family doubles. | `tst_brush_picker_sections::appendedDefaultsKeepTheGroupOrder` |

A drag with a real pointer needs a window system, so it is also checked by hand
under X11; the automated case sends the drop event.
