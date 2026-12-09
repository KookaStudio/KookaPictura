# Tasks

## Tests

- [x] Add the X11 native probe and the `tst_document_float` case that checks the
  float's `WM_TRANSIENT_FOR` under xcb.

## Implementation

- [x] Add `native_window_x11.{h,cpp}` with the transient hint and probe.
- [x] Apply the hint after a floating document window is shown.
- [x] Register the source and link libX11 when it is available.

## Spec and tracking

- [x] Add the `document/document-windows` delta.
- [x] Write `test-plan.md`.

## Verification

- [x] Build and run `ctest --test-dir build -R '^tst_document_float(_[0-9]+)?$'`.
- [x] Run the xcb test under Xvfb and check the visible stacking.
- [x] Run `python3 scripts/check-test-plan.py`.
- [x] Run `openspec validate --all --strict`.
- [x] Archive the change.
