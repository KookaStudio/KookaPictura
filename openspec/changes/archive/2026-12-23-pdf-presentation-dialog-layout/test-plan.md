# Test plan

| Scenario | Steps | Expected result | Coverage |
|---|---|---|---|
| `pdf_layout_save` | Open PDF Presentation, inspect the group placement and mode radios, and add then remove a source. | The controls are grouped, radio modes are exclusive, and Save is enabled only with a nonempty list. | `tst_automate_generators::presentationLayoutAndSaveState`, `tst_pdf_presentation::presentationControls` |
| `pdf_layout_edit_sources` | Duplicate a selected row, sort by name, move a row through the list model used for drag ordering, use the move buttons, and remove one duplicate. | The export list follows the resulting display order, and duplicates are independent rows. | `tst_automate_generators::presentationOrderAndDuplicates` |
| `pdf_layout_open_files` | Add a disk file, toggle Add Open Files, duplicate an open-view row, and clear the toggle. | Open views and their duplicates are removed, and the disk file remains. | `tst_automate_generators::presentationIncludesLiveDocuments` |
