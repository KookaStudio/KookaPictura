# Tasks

## 1. Planning gate

- [x] 1.1 Write `test-plan.md` with one row per spec scenario; `python3 scripts/check-test-plan.py` passes.

## 2. Regression tests (Qt)

- [x] 2.1 Add `tst_refine_edge::largeDocumentDialogPreviewsAndApplies`: open Refine Edge on a 4000×4000 document with a selection, set Radius 10, assert the preview is the 220 px proxy, click OK, and assert one `Refine Edge` state and a remaining selection.
- [x] 2.2 Add `tst_refine_edge::largeDocumentPreviewMatchesCommit`: preview and commit the same 4000 px edge and assert the proxy edges agree within two proxy pixels.

## 3. Verification

- [x] 3.1 Build `tst_driver_selection`; `ctest --test-dir build -R '^tst_refine_edge$' --output-on-failure` passes.
- [x] 3.2 Run `cargo fmt --all --check`, `cargo clippy --workspace --all-targets -- -D warnings`, and `openspec validate --all --strict`.
- [x] 3.3 Archive the change; `scripts/check-openspec-archived.sh` passes.
