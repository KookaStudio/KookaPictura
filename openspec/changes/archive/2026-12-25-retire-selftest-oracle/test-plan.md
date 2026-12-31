| Scenario | Steps | Expected | Coverage |
| --- | --- | --- | --- |
| `tr_single_document_capture` | Run the application with two_layers.psd and then a missing document | One summary per process and no pass for a failed composition | `tst_editor_workflow::missingDocumentSmoke`, `tst_editor_workflow::documentSmoke`, `report_tests::run_self_check` |
| `tr_unique_checks_preserved` | Drive the ordered fixture with the application as the GPU probe child and simulate late failure and skip | 495 unique checks preserve failure and skip, excluding the three cases already retired by #953 | `tst_editor_workflow::editorChecks`, `tst_editor_workflow::checkOutcomes` |
| `tr_mode_conditional_checks` | Run headless without a document | Scratch only with one summary | `tst_editor_workflow::scratchSmoke` |
