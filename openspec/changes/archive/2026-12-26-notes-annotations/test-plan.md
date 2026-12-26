| Scenario | Steps | Expected result | Coverage |
| --- | --- | --- | --- |
| Edit note options | Set defaults, add, select, inspect swatch, edit and undo | Independent metadata and restored author | `tst_info_panel::noteOptions` |
| PSD notes | Check native flags and carriage returns, read two notes, remove and resave | Ordered metadata and no stale records | `pictura-codec::psd_notes_round_trip` |
| TIFF notes | Save both layer modes and read metadata | Matching notes | `pictura-codec::tiff_notes_round_trip` |
| PDF notes | Check PDFDocEncoding, crop and scale, inspect page and editable data | Nonprinting notes with title and RGB | `pictura-codec::pdf_notes_round_trip`, `pictura-codec::pdf_annotation_strings` |
| Damaged annotations | Cut encoded records at every byte | No partial notes or panic | `pictura-codec::truncated_notes_are_ignored` |
