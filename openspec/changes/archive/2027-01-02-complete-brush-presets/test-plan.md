# Brush library tests

| Scenario | Steps | Expected result | Coverage |
|---|---|---|---|
| Browse shared brushes | Open the panel, change view, hover and pick a row | Preview and active tip update without dismissal | `tst_extended_brush_tips::browseSharedBrushes` |
| Legacy records | Decode synthetic v1 and v2 records and truncate a record | Geometry and pixels load, truncation fails | `pictura-codec::legacy_brush_records` |
| Exchange brushes | Write and read a mixed set with a linked texture and reject excessive malformed samples | Names, masks, settings and the texture record survive, with an explicit texture rendering warning | `pictura-codec::exchange_brushes` |
| Apply erodible and dynamic settings | Save an erodible brush with flipped angle and airbrush, change settings and reselect | Media, angle, flips, airbrush and unlocked dynamics return while locked settings survive | `tst_extended_brush_tips::restoreBrushSettings` |
