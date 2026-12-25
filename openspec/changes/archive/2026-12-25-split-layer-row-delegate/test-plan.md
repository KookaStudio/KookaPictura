# Test plan

This behavior-preserving split has no new spec scenarios. Existing Qt cases cover these regression risks.

| Scenario | Steps | Expected result | Coverage |
| --- | --- | --- | --- |
| Thumbnail painting | Render a fill layer row. | The thumbnail shows the fill preview. | `tst_layers_panel_bundle::fillThumbnailPaintsPreview` |
| Label hit testing | Double-click inside and outside the rendered name. | The rename hit area follows the label. | `tst_layers_panel_bundle::renameHitAreaMatchesRenderedLabel` |
| Editor bounds | Edit a row with a lock badge. | The editor ends before the badge. | `tst_layers_panel_bundle::renameEditorStopsBeforeLockBadge` |
| Group destination | Drop into an open group. | The group stays expanded. | `tst_layers_panel_fixes::dropIntoOpenGroupKeepsExpanded` |
| Background boundary | Attempt a drop below Background. | The drop is refused. | `tst_layers_panel_fixes::dropBelowBackgroundRefused` |
| Isolation | Enter and leave isolation. | The tree restricts then restores visible rows. | `tst_layers_panel::isolationMode` |

During integration, inspect includes and class definitions for the boundaries in design.md and run the file-size guard after removing the panel exception.
