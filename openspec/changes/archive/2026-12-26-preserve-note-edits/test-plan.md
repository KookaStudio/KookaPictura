| Scenario | Steps | Expected result | Coverage |
| --- | --- | --- | --- |
| Navigate during author input | Type and navigate before focus loss | Original author changes only | `tst_info_panel::noteOptions` |
| Reuse note defaults | Save and restore settings and create in a second document | Matching metadata | `tst_info_panel::noteOptions` |
| Edit imported records | Edit and delete records with MacRoman names and custom metadata | Untouched bytes survive | `pictura-codec::preserve_note_records` |
| Import transformed page | Import inherited rotation and offset boxes | Anchor aligns with page | `pictura-codec::transformed_page_notes` |
