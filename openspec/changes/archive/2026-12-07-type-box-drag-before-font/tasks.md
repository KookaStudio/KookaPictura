# Tasks

## 1. Tests

- [x] 1.1 Add `tst_paragraph_type::dragBoxBeforeFontLoad`: forget the session font, reset the load counter, press and drag, and assert the box follows the drag with no load; release and assert the load and the text preview.
- [x] 1.2 Keep the existing `tst_paragraph_type` cases green.

## 2. Implementation

- [x] 2.1 Add the font-load counter, reset, and forget hooks in `type_fonts.{h,cpp}`.
- [x] 2.2 Give `refreshOverlay()` an optional text pass and keep the frame fields in every pass.
- [x] 2.3 Use the frame-only pass for a new session's press and for the box drag; run the full pass on release.
- [x] 2.4 Defer `textEditingChanged` for a new box so the Character panel's font registration also waits for the release.

## 3. Verification

- [x] 3.1 Build the shell and run `tst_paragraph_type`.
- [x] 3.2 Run `openspec validate --all --strict`, the file-size/guard checks, and `check-test-plan.py`.
- [x] 3.3 Archive the change.
