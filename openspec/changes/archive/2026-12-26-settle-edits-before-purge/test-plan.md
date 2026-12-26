| Scenario | Steps | Expected result | Coverage |
|---|---|---|---|
| `purge_pending_move` | Delay a full-layer Move on a large grayscale document and dispatch Purge Histories while pending | The Move is the sole state, with no pending composite, undo or redo | `tst_large_document::purgeSettlesPendingMove` |
