# Tasks

## Tests

- [x] Write the restart regression test with two stacked groups resized away
  from their defaults.
- [x] Add a maximized-restart case.
- [x] Add an iconic-restart case that expands back to normal mode.
- [x] Add a drag-save case that waits for the coalesced session write without
  calling `saveSession()`.

## Implementation

- [x] Serialize a per-group `height` in `PanelColumn::savePanelState`.
- [x] Restore the heights after `PanelHost::regroupAndApply` rebuilds the groups.
- [x] Defer a restore until the splitter has geometry, including a rail-to-normal
  flip and a maximized window.
- [x] Capture normal-mode heights before the iconic strip hides the splitter.
- [x] Coalesce a divider drag into one session write and let a real drag replace
  the stored heights.

## Spec and tracking

- [x] Update the `ui/panel-column` delta.
- [x] Write `test-plan.md` for every scenario.

## Verification

- [x] Build and run `tst_dock_panel_heights_restart`.
- [x] Run `tst_workspaces`, `tst_floating_workspaces`,
  `tst_floating_workspaces_restart`, `tst_panels_parity`,
  `tst_panel_drag_release`, `tst_session_store`, `tst_panel_host`.
- [x] Run `python3 scripts/check-test-plan.py`, `openspec validate --all
  --strict`, `scripts/check-file-size.sh`, and `scripts/guard.sh`.
- [x] Archive the change with `openspec archive`.
