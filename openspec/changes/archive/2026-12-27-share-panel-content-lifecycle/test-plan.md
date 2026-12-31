| Scenario | Steps | Expected | Coverage |
| --- | --- | --- | --- |
| `content_explicit` | Add a layer, directly refresh Layers and History, drain timers | One immediate rebuild each | `tst_edit_refresh::explicitRefreshConsumesPendingWork` |
| `content_burst` | Add two layers in one event turn and drain timers | One Layers snapshot, one Layer Comps reset and one History reset showing both edits | `tst_edit_refresh::panelBurstShowsLatestState` |
| `content_region` | Commit a stroke after a notifying edit | Latest history and pixels visible | `tst_edit_refresh::aStrokeCommitRefreshesPanels` |
| `content_switch` | Queue a layer edit then open a second document | One bind without a second snapshot | `tst_edit_refresh::queuedRefreshDoesNotFollowDocumentSwitch` |
| `content_host` | Bind the empty surface, schedule and explicitly refresh | One immediate rebuild, unchanged binding count, no delayed rebuild | `tst_panel_host::explicitRefreshAfterBind` |
| `content_visibility_burst` | Add a layer and toggle the background before queued delivery | Layers rebuilds once and shows the new layer and visibility | `tst_edit_refresh::visibilityPatchPreservesQueuedStructure` |
| `content_save` | Paint, explicitly refresh Info and save as PSD before the stroke debounce | Info shows the saved path, file size and unmodified state | `tst_info_panel::documentDetailsTrackFileState` |
| `content_hidden_controls` | Enable Move controls and hide the active layer before panel delivery, then drag | The box disappears and dragging leaves the layer and history unchanged | `tst_transform_controls::hiddenLayerShowsNoControlsOrMove` |
| `content_visibility_commands` | Unlock the active layer and hide it before panel delivery | Puppet Warp is disabled before the debounce | `tst_puppet_warp::targetEligibility` |
| `content_region_selection` | Alt-drag two selected layers and process the next event turn | The copies are selected immediately after the move commit | `tst_alt_drag_duplicate::altDragDuplicatesTheSelection` |
| `content_history_source` | Commit strokes below and at the History States limit and process one event turn after each | History selects the new row and shows the shifted source rows even at a fixed index before thumbnail delivery | `tst_edit_refresh::aStrokeCommitRefreshesPanels` |
| `content_save_snapshot` | Enable automatic snapshots and save as PSD | History displays the new snapshot | `tst_history_options::autoSaveSnapshot` |
