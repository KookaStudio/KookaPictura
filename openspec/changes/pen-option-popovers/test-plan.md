# Test Plan

| Scenario | Steps | Expected result | Coverage |
| --- | --- | --- | --- |
| Shape appearance popovers | Open Pen Shape Fill and Stroke menus and inspect the line selector and link. | Visual palette, line samples, alignment and horizontal link are available. | `tst_pen_drawing_options::appearancePopovers` |
| Path command menus | Open Pen path command menus with no editable components. | Operation choices and grouped alignment and stack commands are present; component-only commands are disabled. | `tst_pen_drawing_options::pathCommandPopovers` |
| Arrange selected components | Space paths with unequal widths and bring the first path to front. | Edge gaps become equal, stack order changes, and Undo restores each edit. | `tst_path_selection_options::spacingAndStacking` |
| Path display settings | Open Pen settings and change thickness and Rubber Band. | The line preview and shared Pen options update. | `tst_pen_drawing_options::pathDisplayPopover` |
