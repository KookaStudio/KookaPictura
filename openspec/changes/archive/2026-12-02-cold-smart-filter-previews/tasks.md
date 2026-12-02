## 1. Bounded source preparation

- [x] 1.1 Admit cold preparation against the existing staging estimate, source budget, and decode limits.
- [x] 1.2 Decode a retained stored merge with the existing budgeted PSD reader and pass it to detached staging.
- [x] 1.3 Add decoder and cold staging regression tests.

## 2. Dialogs

- [x] 2.1 Coordinate one cancellable cold decode per view and discard stale results.
- [x] 2.2 Refresh the main Gallery and Shear previews from current parameters after a cold result.
- [x] 2.3 Map worker and Qt coverage to the preview scenarios.

## 3. Handoff

- [x] 3.1 Complete source review, update tracking, and archive the change.
- [x] 3.2 Report verification for the separate build executor.

Rust and Qt execution and launcher verification await the separate build executor.
