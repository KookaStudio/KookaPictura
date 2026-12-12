# Test plan

Rows are keyed by the delta's scenario tags. Qt Test rows run offscreen through
`ctest` after building `tst_driver_selection`.

| Scenario | Steps | Expected | Coverage |
|---|---|---|---|
| `re_large_document` | Open a 4000×4000 document with a selection; open Refine Edge, set Radius 10, read the preview size, click OK. | The preview is 220×220 (the proxy, not the document), the history gains one `Refine Edge` state, and a selection remains. | `tst_refine_edge::largeDocumentDialogPreviewsAndApplies` |

Additional reduced-level coverage: `tst_refine_edge::largeDocumentPreviewMatchesCommit`
checks the proxy preview's edge against the committed edge on the same 4000 px
document within two proxy pixels. The existing
`tst_refine_edge::previewMatchesCommitWithinProxyTolerance` covers the level-0
(400 px) path, and
`tests_profiles::memory::readers::preview_heap_holds_no_composite` guards the
reduced-level reader's heap.
