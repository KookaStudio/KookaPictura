# Test plan

| Scenario | Steps | Expected | Coverage |
|---|---|---|---|
| `dtw_arrange_tile_all` | Open three documents, choose `Tile All Vertically`, then `Tile All Horizontally`. | The first layout is one row of three equal columns in cycle order; the second is one column of three equal rows. | `tst_document_arrange_layouts::arrangeLayoutsColumns` |
| `dtw_arrange_up2` | Open two documents, choose `2-up Horizontal`, then `2-up Vertical`. | The first stacks two panes in one column; the second places them side by side in two columns. | `tst_document_arrange_layouts::arrangeLayoutsColumns` |
| `dtw_arrange_up3` | Open three documents, choose `3-up Horizontal`, then `3-up Vertical`. | The first stacks three panes in one column; the second places them side by side in three columns. | `tst_document_arrange_layouts::arrangeLayoutsColumns` |
| `dtw_arrange_stacked` | Open three documents, activate the second, choose `3-up Stacked`. | The active pane spans both rows of the left column, the other two panes stack in the right column, and the second document stays active. | `tst_document_arrange_layouts::arrangeLayoutsStacked` |
| `dtw_arrange_grid` | Open four documents and choose `4-up`; open six and choose `6-up`. | The first is a 2×2 grid; the second is a 3×2 grid. | `tst_document_arrange_layouts::arrangeLayoutsGrid` |
| `dtw_arrange_repeat` | Open three documents and choose `2-up Vertical`. | The third pane starts a second block below the first pair; the second block's right cell is empty. | `tst_document_arrange_layouts::arrangeLayoutsExtra` |
| `dtw_arrange_switch` | Open four documents, choose `Tile`, then `Tile All Horizontally`. | The same four panes remain tiled, now in one column of four rows. | `tst_document_arrange_layouts::arrangeLayoutsSwitch` |
| `dtw_arrange_layout_disabled` | Open one document and refresh the menu. | Every layout preset is disabled. | `tst_document_arrange_layouts::layoutCommandsDisabled` |
| `dtw_match_rotation` | Open two documents, rotate the active canvas 30°, choose `Match Rotation`. | The other canvas is at 30° and the active canvas is unchanged. | `tst_document_arrange_layouts::matchRotation` |
| `dtw_arrange_menu_sections` | Open `Window > Arrange` with a document open and read the action order. | The presets and `Consolidate All to Tabs` end at a separator, then `Cascade` through `Float All in Windows`, a separator, the Match commands, a separator, and `New Window For …`. | `tst_document_arrange_layouts::arrangeMenuSections` |
| Visual match to the reference screenshot | Open the Arrange submenu in the running app and compare with the issue's Photoshop screenshot. | The four sections and their spacers match the reference; labels read as in the screenshot. | manual: the exact CS6/CC menu chrome is a real-window visual check |
