## 1. Regression checks

- [x] 1.1 Add explicitRefreshConsumesPendingWork, panelBurstShowsLatestState and queuedRefreshDoesNotFollowDocumentSwitch. Exercise a preceding edit in aStrokeCommitRefreshesPanels.

- [x] 1.2 Cover immediate host refresh with explicitRefreshAfterBind.
- [x] 1.3 Count Layer Comps resets in panelBurstShowsLatestState and cover visibilityPatchPreservesQueuedStructure.

## 2. Shared lifecycle

- [x] 2.1 Register view-dependent content once for binding and refreshing.
- [x] 2.2 Route document changes and post-stroke presentation through PanelHost and remove local change subscriptions.
- [x] 2.2.1 Invalidate Info for file state changes even after direct refresh.
- [x] 2.2.2 Sync idle Move controls on active document visibility changes.
- [x] 2.2.3 Preserve queued selection delivery across region commits and update visibility-dependent commands.
- [x] 2.2.4 Deliver newly recorded history rows before thumbnail updates.
- [x] 2.2.5 Include automatic save snapshots in file state refreshes.
- [x] 2.3 Run Qt panel and edit refresh suites, workspace tests and repository gates.
