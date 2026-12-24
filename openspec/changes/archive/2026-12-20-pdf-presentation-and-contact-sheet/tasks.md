# Tasks

## 1. Resolve scoped decisions

Both PDF output modes share the admitted streaming writer. Loop After Last Page and Bridge intake remain tracked under #619.

- [x] Resolve full-screen presentation, timed advance and transitions using the Adobe guide and ISO 32000-1. Keep Loop After Last Page pending under #619.
- [ ] Track the documented Bridge source and its relationship to the Bridge non-goal as pending follow-up scope under #619.
- [ ] Implement the stated Pictura contact-sheet defaults, supported modes, folder ordering, geometry and failure semantics; compare to CS6 evidence when available and track unverified parity.
- [ ] Confirm the existing PDF writer and document pipeline support each affected option and bounded resource use; document any dependency decision before adding one.

## 2. Tests before implementation

- [x] Write `tst_automate_generators::contactSheetMenuWithoutDocument`, `tst_pdf_presentation::opensWithoutDocument`, `tst_pdf_presentation::cancelBeforePublication`, and `pictura-app::invalid_count_and_late_load_failure_preserve_destination`, and `pictura-app::pdf_presentation_write_failure_preserves_destination`.
- [x] Write `tst_pdf_presentation::reorderAndDuplicate`, `tst_pdf_presentation::openDocument`, and `tst_pdf_presentation::reopensPages`.
- [x] Write `tst_pdf_presentation::resourceLimits`, `pictura-codec::streamed_pdf_keeps_page_order_and_accepts_500`, `pictura-app::admission_precedes_load_and_overflow_is_refused`, `pictura-app::worker_requests_admission_before_loading`, and `pictura-app::cancel_during_page_keeps_existing_destination`.
- [x] Write `pictura-codec::offset_overflow_is_refused_before_writing` and `pictura-codec::classic_xref_limit_is_refused_before_writing`.
- [x] Write `pictura-app::pdf_source_orientation_and_policy`, `pictura-app::large_unrelated_jpeg_resources_are_discarded`, `pictura-app::reordered_jpeg_icc_is_honored`, and `pictura-app::pdf_destination_aliases_source`.
- [x] Write `tst_pdf_presentation::sourceLimits`, `pictura-app::dimensions_and_estimate_are_checked`, `pictura-app::only_plain_8_bit_open_documents_are_accepted`, `pictura-app::reservation_lifetime`, and `pictura-app::minimal_snapshot_excludes_unrelated_metadata_and_layers`.
- [ ] Write `tst_contact_sheet::folderPagination`, `tst_contact_sheet::captionsAndFlatten`.
- [ ] Write `tst_contact_sheet::folderOrderAndErrors`, `tst_contact_sheet::invalidGeometry`, and `tst_contact_sheet::cancelJob`.
- [ ] Write `pictura-render::grid_order_and_spacing` and `pictura-render::best_fit_rotation`.

## 3. Implementation

- [ ] Wire both command catalogue rows, handlers, document-modal dialogs, and test/build registrations without changing other Automate commands.
- [ ] Implement source collection and ordered, duplicate-preserving PDF output in both modes with the specified practical limits, held page reservations, explicit refusals, safe writes, progress and cancellation.
- [ ] Implement sheet creation, page overflow, document mode/resolution, grid geometry, rotation, captions and flattening, with source lifecycle and error handling.
- [ ] After all code is complete, build once under the CPU-budget wrapper; fix and rebuild only when code changes. Run appropriate tests and repository checks under the documented wrappers.
- [ ] Review and update ROADMAP.md and PARITY.md together for shipped coverage; update STATE and parity-gap documentation only with required docs authorization. Track Loop After Last Page and Bridge as explicitly incomplete under #619; archive this partial-slice change in the shipping PR and list any manual rows in its body.

## Contact-sheet bounded subset

- [ ] Enforce the PNG/JPEG, byte, dimension, input, cell, page and layer limits with checked estimates and retain page and source reservations until publication or discard.
- [ ] Add source-byte binding, dimension mismatch, reservation refusal, cancellation and reservation-lifetime regression checks.

- [ ] Wire and test full-screen PDF presentation controls and native metadata. Verify the standard fields automatically and include the manual PDF playback check.
- [x] Resolve the PDF extension before overwrite confirmation and match both generators' disk-source selection to the supported PNG and JPEG suffixes. Add focused Qt Test coverage for the final PDF destination, source filter, and mixed contact-sheet folders.
