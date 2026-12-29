# Test plan

| Scenario | Steps | Expected | Coverage |
|---|---|---|---|
| `bpp_sections` | Open the picker with the default library. | Four families hold all brushes; each header has its own row. | `tst_brush_picker_sections::builtInsListInFamilies`, `tst_brush_picker_sections::headersKeepTheirOwnRow` |
| `bpp_section_import` | Import a generated `.abr`, save the set, and read it back. | The file name is a section before and after the save. | `tst_brush_picker_sections::importedFileNamesItsSection` |
| `bpp_section_collapse` | Click a header twice, searching in between. | Its brushes hide, a search finds them, and they return. | `tst_brush_picker_sections::headerClickCollapses` |
| `bpp_search_default` | Open the picker and type a brush name, then a section name. | The field is visible; only matches are listed. | `tst_brush_picker_sections::searchShowsByDefaultAndFinds` |
