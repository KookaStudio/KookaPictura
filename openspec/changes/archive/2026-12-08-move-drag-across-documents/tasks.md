# Tasks

## 1. Tests first

- [x] 1.1 `pictura-render` tests in `layer_ops/tests_transfer_convert.rs`: the
  five `transfer_*` conversion tests, the three `place_*` tests, and the two
  `selection_source_*` tests named in `test-plan.md`.
- [x] 1.2 New Qt suite `tst_move_drag_documents` (registered in
  `crates/pictura-app/cpp/tests/CMakeLists.txt`) with the cases named in
  `test-plan.md`.
- [x] 1.3 Change the Grayscale refusal in
  `tst_layers_panel::dragLayerOntoAnotherDocument` and
  `tst_layer_target::crossDocumentMultiCopySelectsCopies` to the conversion.

## 2. Engine

- [x] 2.1 `transfer_convert.rs`: `conform_for_transfer` (scratch document,
  conversion order of design D1) and `selection_transfer_source` (D4).
- [x] 2.2 `transfer_place.rs`: `DropPlacement` and `place_copies` (D2).

## 3. Bridge and shell

- [x] 3.1 `copy_layers_from_document` converts through `conform_for_transfer`,
  takes a placement, and reports a layerless-mode refusal; add
  `copy_selection_from_document`.
- [x] 3.2 `frame`: `copyLayersFromDocument` and `copySelectionFromDocument`
  take the target view and placement.
- [x] 3.3 `file_drop_router`: target the canvas's document, read the grab
  payload, pick the placement, route the pixels payload, show the refusal.
- [x] 3.4 `tool_move.cpp` hands off over canvases with the grab point;
  `tools_selection_move.cpp` hands off a content move as a pixels drag.

## 4. Trackers and verification

- [x] 4.1 Update `PARITY.md` / `ROADMAP.md` rows if a row covers this.
- [x] 4.2 Build, run the affected suites, `verify-fast.sh`, then archive.
