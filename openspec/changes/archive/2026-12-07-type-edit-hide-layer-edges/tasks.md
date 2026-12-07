# Tasks

## 1. Tests

- [x] 1.1 Add `tst_type_tools::hidesUsedCharBboxWhileTyping` covering the type edit session scenario from the test plan.
- [x] 1.2 Keep the existing Layer Edges tests (`tst_view_menu::layerEdges`, `tst_view_menu::contentMoveLeavesOverlays`, `tst_move_feedback::largeTypeMoveKeepsLayerEdgesOnTheText`) green.

## 2. Implementation

- [x] 2.1 In `PicturaMainWindow::refreshLayerEdges`, draw no outline for the document whose type session is active, and store an empty cache so the outline recomputes when the session ends.
- [x] 2.2 Connect `ToolController::textEditingChanged` to refresh the layer edges so the outline hides and returns at the session boundary.

## 3. Verification

- [x] 3.1 Build the shell and run `tst_type_tools`, `tst_view_menu`, and `tst_move_feedback`.
- [x] 3.2 Run `cargo fmt --all`, `openspec validate --all --strict`, the file-size/guard checks, and `check-test-plan.py`.
- [x] 3.3 Archive the change and update the verification record.
