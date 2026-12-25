# Tasks

## 1. Capture the save contract before implementation

- [x] 1.1 Add `equal_pixels_keep_source_encoding` with byte assertions for composite and layer samples.
- [x] 1.2 Add `stale_cmyk_evidence_cannot_select_planes` with independent retained-data and profile changes.
- [x] 1.3 Add `native_reuse_checks_geometry_and_pixels` with exact 16-bit and 32-bit sibling comparisons.
- [x] 1.4 Add `mode_eligibility_tracks_pixel_edits` with header and plane assertions for each conditional mode.

## 2. Unify selection and encoding

- [x] 2.1 Expose checked source access and validated match evidence in core. Confirm cache metadata remains excluded from equality and source_native covers geometry.
- [x] 2.2 Route native-depth composite and layer emission through the private codec interface. Check source_native preserves unaffected samples.
- [x] 2.3 Move Lab and CMYK matching and fallback behind that interface. Check source_equal, source_stale and the existing zero-forward-conversion assertions.
- [x] 2.4 Route Indexed, Bitmap and Duotone/legacy Multichannel eligibility and emission through the same interface. Check source_mode and remove duplicate writer decisions.

## 3. Integration

- [x] 3.1 After implementation, run the budgeted pictura-core and pictura-codec suites including color modes, lossless saves, cache and round trips. Record any skipped external oracles.
- [x] 3.2 Review ROADMAP.md and PARITY.md for coverage changes before archive. Archive the finished change and run strict OpenSpec and test-plan checks.
