# Tasks

## 1. Resolve implementation blockers and write tests

- [ ] 1.1 Review the explicit unverified Pictura defaults for unique numeric suffixing, no upscaling and safe action preflight; verify the spec and design state them consistently.
- [ ] 1.2 Write Qt Test cases `tst_image_processor::controlsAndRawBoundary` and `tst_image_processor::settingsRoundTrip`, and register the suite; verify the named cases exist.
- [ ] 1.3 Write Qt Test cases `tst_image_processor_run::folderWritesAllFormats`, `openDocumentsUseCurrentContent`, `rawInputIsReported`, `formatOptionsReachWriters`, `resizeFitsBounds`, `jpegConversionDoesNotAffectPsd`, `copyrightAndIccSurvive`, `iccCanBeOmitted`, `actionRunsWithoutDialog`, `actionFailureIsReported`, `cancelStopsAndCleansUp`, `collisionRefusesBeforeProcessing`, `smallImagesAreNotUpscaled`, `jpegQualityMapping`, `unsafeNestedActionIsRefused`, `actionPreservesOpenSource`, `formatResizeOptionsAreIndependent`, `memoryRefusalCleansUp`, `documentSwitchIsRefused`, `dialogAndProgrammaticOutputsMatch`, `interveningDestinationIsNotOverwritten`, `jpegRejectsUnsupportedModeAndDepth`, `jpegRetainsRgbProfile`, `predecodeRefusalAvoidsAllocation`, `metadataRefusalCleansUp`, `retainedModeAndDepthControlJpeg`, `rawUsesPerFileSettings`, `rawReusesFirstSettingsWithoutPersisting`, `rawUnsupportedSettingIsReported`, and `rawDialogCancelStopsRun`, `jpegDepthConversionIsIsolated`, `firstProfileAppliesToOrdinaryInputs`, and `unsupportedFirstProfileIsReported`; register the suite and verify each planned case exists.
- [x] 1.4 Write `pictura-script::preflight_checks_both_conditional_branches`, `preflight_ignores_disabled_steps`, `preflight_rejects_cycles_and_unknown_steps`, and `preflight_shared_branch_dag_and_depth_limit` as specified in the test plan before implementing preflight.

## 2. Processor and writers

- [ ] 2.0 Implement the Qt-free allowlist preflight; verify its three Rust test cases and report unsupported steps before execution.

- [ ] 2.1 Implement source resolution, independent output variants, atomic no-clobber publication with unique suffix retry, JPEG RGB depth conversion and unsupported-mode refusal, independent per-format document-level resize, colour and metadata processing with checked admission for concurrently live file, decode, document/composite, Qt encoder, Rust copy and metadata buffers and cleanup; process supported Raw with existing settings and first-image reuse; explicitly report unsupported Raw and settings; exercise the source, resize, sRGB and metadata cases in the plan.
- [ ] 2.2 Route mapped JPEG quality, PSD compatibility and TIFF compression and profile choices to correct writers; explicitly inject JPEG metadata and preserve TIFF IPTC and ICC; verify the actual IPTC notice after mutation and report unrewritable metadata; verify `formatOptionsReachWriters`, `copyrightAndIccSurvive` and `iccCanBeOmitted`.
- [ ] 2.3 Integrate suppressed action playback, asynchronous completion, cancellation, failure reporting and temporary-document ownership; verify the action, cancellation and ownership cases.

## 3. Dialog and integration

- [ ] 3.0 Implement the first-image profile chooser for sRGB, Adobe RGB and ProPhoto RGB, carry its selection through the run and convert later PSD/JPEG input copies; verify `firstProfileChoices`, `firstProfileAppliesToOrdinaryInputs` and `unsupportedFirstProfileIsReported`.
- [ ] 3.0a Write and verify Raw settings validator cases `rawOrdinaryMetadataIsTolerated`, `rawMalformedSettingIsReported`, and `rawUnsupportedNonDefaultIsReported`; reject only meaningful unsupported non-default develop settings and malformed known fields.

- [ ] 3.1 Implement the dialog, validation, settings save/load, Raw reuse control and command registration; verify the dialog cases and Raw boundary case.
- [ ] 3.2 Use the same processor for the dialog and programmatic entry point; verify both produce equivalent selected outputs.
- [ ] 3.3 Review ROADMAP.md and PARITY.md and update coverage with #619 still partial; update the state anchor if the milestone ships, and archive this change as required by repository workflow.

## 4. Integration verification

- [ ] 4.1 After implementation is complete, build once under the CPU budget, fix errors and rebuild only after code changes; run the planned tests and required gates.
