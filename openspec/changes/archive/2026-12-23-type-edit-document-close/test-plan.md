# Test Plan

| Scenario | Steps | Expected result | Coverage |
| --- | --- | --- | --- |
| `tedc_close_only` | Open one clean document, pick Horizontal Type, click and type "Close", set the non-interactive unsaved choice to Don't Save, close the document. | No crash; one prompt counted; no documents remain. | `tst_type_document_close::closeOnlyDocumentMidEdit` |
| `tedc_cancel` | As above, answer Cancel. | Document still open; no text session active; a type layer reads "Close". | `tst_type_document_close::cancelKeepsCommittedText` |
| `tedc_other_document` | Open two documents, type uncommitted on the active one, close the other (non-interactive Discard). | Session still active on the remaining document; no type layer added yet. | `tst_type_document_close::closingOtherDocumentKeepsSession` |
| `tedc_unbind_commits` | Type uncommitted on the only document, then call `documentRegistry()->removeDocument(index)` (the issue's stack, skipping the close hook). | No crash; no documents; `tools->canvas()` is null. | `tst_type_document_close::removeMidEditDoesNotCrash` |
| `tedc_tab_switch` | Type uncommitted on document A, activate document B, then click, type, and commit on B. | A has one new type layer and one history state; B has exactly one type layer. | `tst_type_document_close::tabSwitchMidEditCommitsOnce` |
