## 1. Tests

- [x] 1.1 Add `pictura-script` batch tests for `BatchSource::Bridge` validation and JSON round-trip.
- [x] 1.2 Update `tst_batch_dialog` for the `Bridge` Source entry and its disabled Folder-only controls.
- [x] 1.3 Add `tst_batch_run` slots for Bridge current-folder resolution and selected-file precedence.

## 2. Engine and app

- [x] 2.1 Add `BatchSource::Bridge` to `pictura-script::batch` and accept it in validation without a source folder.
- [x] 2.2 Mirror `Bridge` in `BatchOptions::Source`, `BatchOptions::toJson`/`fromJson`, and the Batch dialog Source combo.
- [x] 2.3 Add the frame Files-panel accessor and resolve Bridge inputs in `BatchRunner` from the Files panel selection or current folder.
- [x] 2.4 Update `PARITY.md` and `ROADMAP.md` to record Bridge shipped and Import remaining on #1406.

## 3. Verify

- [x] 3.1 Build and run the focused Rust and Qt tests, then `scripts/verify-fast.sh`.
- [x] 3.2 Validate OpenSpec and archive the change.
