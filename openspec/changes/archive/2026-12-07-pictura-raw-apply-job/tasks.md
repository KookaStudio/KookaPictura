# Tasks

## 1. Tests

- [x] 1.1 Add `jobMatchesSynchronousPixels`, `applyShowsProgress`, `cancelLeavesDocumentUnchanged` and `ineligibleTargetStartsNoJob` to `tst_pictura_raw` per the test plan.

## 2. Bridge

- [x] 2.1 Extract `apply_raw` from `apply_pictura_raw_filter` in `impl_pictura_raw.rs`.
- [x] 2.2 Add `start_pictura_raw_job` (`start_job`, influence-rect damage) and declare it in the document-job bridge.
- [x] 2.3 Regenerate the verb manifest.

## 3. Shell

- [x] 3.1 Add `applyPicturaRaw` to `pictura_raw_dialog.{h,cpp}` over `runSourceCommand`.
- [x] 3.2 Call it from the Filter > Pictura Raw… handler in `menu_registrar.cpp`.

## 4. Trackers

- [x] 4.1 Review `ROADMAP.md` and `PARITY.md`.
