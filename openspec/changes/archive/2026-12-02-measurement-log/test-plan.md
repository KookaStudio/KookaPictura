# Test plan

| Scenario | Steps | Expected | Coverage |
|---|---|---|---|
| `ml_edition` | Start Extended, open the panel from the command, and start Standard | Extended has panel and analysis actions; Standard omits all three | `tst_edition_gating::measurementLogIsExtendedOnly` |
| `ml_empty` | Try Record without a line, count or selection | The action cannot append a row | `tst_measurement_log::emptyInputDoesNotRecord` |
| `ml_ruler` | Calibrate 50 pixels per µm, draw and record a 50 px line, then change scale and open another document | The first row retains a length of 1 in µm and a scale factor of 50 | `tst_measurement_log::calibratedRulerSurvivesDocumentSwitch` |
| `ml_count` | Place marks in the active group, record, then clear the group | The logged count stays while marks clear; recording adds no undo state | `tst_measurement_log::countSurvivesClearingMarks` |
| `ml_selection` | Analyze two shared-edge regions with fractional coverage and a connected comb whose provisional labels exceed the final-component limit | Correct cumulative and per-region geometry, stable unique Feature labels, and blank one-pixel circularity | `pictura-app::selection_measurement_separates_regions` |
| `ml_statistics` | Record gray values 100 at full selection and 200 at coverage 128 | Area 383/255, gray mean 51100/383, median 100, density 51100/255, and unweighted RGB bin counts of 1 | `pictura-app::selection_measurement_records_statistics` |
| `ml_limit` | Exceed the final component limit, then the working-label limit | Both refuse without appending partial records | `pictura-app::measurement_component_limit_is_atomic` |
| `ml_points` | Save and edit a named preset, restart the panel, select and delete the preset, deselect a Common point and try recording a disabled tool point | Preset changes persist; the deselected Common cell is absent from display/export on the new row; the refusal offers data points; existing rows and their recorded scale do not change | `tst_measurement_log::dataPointPresetsDoNotRewriteRows` |
| `ml_table` | Select multiple rows, order and size columns, sort numeric values in both directions, then delete a row and a column | Rows sort numerically; deletion and header order are reflected without document edits | `tst_measurement_log::tableOperationsKeepDocumentHistory` |
| `ml_export` | Sort and select part of the table, reorder columns, choose a file and export a histogram | TSV matches the visual projection and numbered CSVs match its rows | `tst_measurement_log::exportProjectsVisibleTable` |
| `ml_export_empty` | Try Export with no rows selected, then with rows selected and the chooser cancelled | No table or histogram directory appears | `tst_measurement_log::cancelAndEmptySelectionDoNotExport` |
