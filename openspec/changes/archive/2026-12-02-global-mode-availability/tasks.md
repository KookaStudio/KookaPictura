# Tasks

## 1. Contract and review

- [x] 1.1 Record the owner-approved evidence, restrictions, and unresolved-cell policy in the audit and delta specs.
- [x] 1.2 Complete the entry-point audit and review the plan against the documented matrix.
- [x] 1.3 Obtain the designated read-only proposal review and address confirmed findings.

## 2. Tests

- [x] 2.1 Write `tst_mode_availability::filterBitmapIndexed`, `pictura_app::filter_depth_matrix`, `pictura_app::filter_mode_matrix`, `pictura_app::native_filter_preserves_authoritative_channels`, `tst_mode_availability::nativeFilter`, `tst_mode_availability::smartSharpenHdr`, and `tst_mode_availability::filterGalleryDepth` for the filter scenarios.
- [x] 2.2 Write `tst_mode_availability::selectionColorRestrictions`, `tst_mode_availability::selectionSaveLoadHdr`, `tst_mode_availability::magneticLassoDepth`, and `tst_mode_availability::healingDepth`, `tst_mode_availability::healingSixteen`, and `tst_mode_availability::differenceCloudsHdr` for the selection, healing and HDR exception scenarios.
- [x] 2.3 Write `tst_mode_availability::adjustmentMatrix`, `tst_mode_availability::adjustmentMask`, `tst_mode_availability::matchColorMode`, `tst_mode_availability::toolRestrictions`, `pictura_app::hdr_recorded_brush_modes_refuse_mask_and_quick_mask`, `tst_mode_availability::hdrTools`, `tst_mode_availability::hdrFillLayers`, and `tst_mode_availability::switchDocuments` for the remaining scenarios.

- [x] 2.4 Write `tst_mode_availability::operationOrigin` and `tst_mode_availability::operationStale`, and `tst_mode_availability::operationReplacement` plus `tst_color_range::replacedOrClosedOriginIsNotTouched`, `tst_lens_correction::staleDialogDoesNotSaveSettings`, and `tst_liquify_dialog::staleOrClosedOriginIsRefused` for captured document identity and stale work.
- [x] 2.5 Write `tst_filter_menu::artisticEntriesDispatchAndApply` and `tst_filter_menu::implementedEntriesDispatch`; extend `tst_filter_menu::nonPixelActiveLayerDisablesFilters` to cover the Artistic and other filter entries in the plan.

## 3. Implementation

- [x] 3.1 Apply the filter matrix to controls, preview, synchronous and asynchronous commit, gallery stacks, repeat and replay; satisfy the filter plan rows.
- [x] 3.2 Apply adjustment, tool, selection and healing rules at their UI and execution boundaries, preserving existing blend gates; satisfy the corresponding plan rows.
- [x] 3.3 Bind editors and jobs to their originating document, recheck captured context before preview and commit, and preserve safe origin commits and established cancellation semantics.
- [x] 3.4 Review roadmap and parity trackers, archive the completed change, and obtain the designated read-only source review; address confirmed findings.
