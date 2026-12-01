# Tasks

## 1. Scenario coverage

- [x] 1.1 Retain `tst_filter_menu::artisticDialogDefaults` and `tst_filter_menu::underpaintingStaysInOneColumn` coverage, preserving existing defaults and layout assertions.
- [x] 1.2 Add `tst_filter_menu::coloredPencilPreviewCommit` and `tst_filter_gallery::coloredPencilBackground` with fixed source and seed, asserting RGB-sensitive preview and commit results.
- [x] 1.3 Add `tst_smart_filter_apply::coloredPencilBackgroundRoundTrip` and `tst_filter_menu::coloredPencilRepeatAndAction` for persisted and replayed color.
- [x] 1.4 Add `pictura_app::colored_pencil_legacy_parameters` for empty and four-slot white fallback, retained values, extended RGB and malformed RGB rejection.
- [x] 1.5 Add `pictura_app::colored_pencil_mixed_gallery_stack` and `tst_smart_filter_apply::coloredPencilMixedGalleryRoundTrip` for legacy and tagged entries before and after other effects, scaled preview, persistence and editing.
- [x] 1.6 Add `tst_smart_filter_apply::coloredPencilEditRetainsColor` for direct and gallery edits, changed controls and legacy white; add `tst_filter_gallery::coloredPencilFreshSession` for restored stacks and fresh capture.
- [x] 1.7 Add `tst_filter_menu::coloredPencilUsesBackgroundSwatch` with a Background layer different from the application background swatch.

## 2. Capture and persistence

- [ ] 2.1 Extend Colored Pencil mapping to carry captured RGB while preserving existing slots and white fallback; verify with `pictura_app::colored_pencil_legacy_parameters`.
- [ ] 2.2 Capture the application background swatch for new direct and gallery sessions, including restored gallery stacks, and propagate it through preview, asynchronous jobs and commit; verify the preview, gallery, fresh-session and swatch-source cases.
- [ ] 2.3 Preserve captured RGB in Smart Filters, saved documents, repeat and actions, including editing existing filters and visible-control changes; verify the round-trip, edit and replay cases.
- [ ] 2.5 Review ROADMAP.md and PARITY.md and update both if feature coverage moves; verify their totals and issue links agree.
- [ ] 2.4 Implement and consume the tagged seven-slot gallery representation alongside legacy four-slot entries in all stack parsing, scaling, recording, replay, serialization and Smart Filter edit paths; verify mixed stacks and malformed data.

## 3. Integration

- [ ] 3.1 Once all code and tests are written, build under the documented CPU budget and run the planned tests and required gates; resolve failures and re-run as needed.
- [ ] 3.2 Review the delta and archive this change as part of the shipping PR, listing any manual plan rows in its body.
