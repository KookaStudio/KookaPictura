# Tasks

## 1. Conditional mode change

- [ ] 1.1 Write `tst_conditional_mode_change::recordSettings`, `pictura-script::conditional_mode_match`, `pictura-script::conditional_mode_skip`, and `pictura-script::conditional_mode_roundtrip`, `tst_conditional_mode_change::matchingPlaybackConverts`, and `tst_conditional_mode_change::unavailableConversion`, `tst_conditional_mode_change::sameMode`, `tst_conditional_mode_change::noDocument`, `tst_conditional_mode_change::refreshedFacts`, `tst_conditional_mode_change::existingConditionalUsesActualMode`, `tst_conditional_mode_change::specialModeDispatch`, and `tst_conditional_mode_change::outsideRecording`, and `tst_conditional_mode_change::indexedPreservesTransparency`; confirm they cover the plan cases before implementation.
- [ ] 1.2 Implement recording, playback and persistence of source modes and target; verify the four conditional-mode tests and existing action tests.
- [ ] 1.3 Connect matching playback to normal conversion paths; preserve unsupported modes and use private versioned persistence; verify relevant conversion and action tests.

## 2. Scan splitting

- [ ] 2.1 Write `pictura-ops::detects_tilted_textured_photos`, `tst_crop_straighten_photos::splitPhotos` and `tst_crop_straighten_photos::selectedPhoto`, `tst_crop_straighten_photos::ambiguousSelection`, and `tst_crop_straighten_photos::noCandidates`, `tst_crop_straighten_photos::noSelection`, and `tst_crop_straighten_photos::stagingFailure`, and `tst_crop_straighten_photos::memoryRefusal`, `tst_crop_straighten_photos::detectorMemoryRefusal`, `tst_crop_straighten_photos::outputMemoryRefusal`, `pictura-ops::rejects_excessive_candidate_count`, and `tst_crop_straighten_photos::complexStackRefusedBeforeComposite`; confirm they cover the plan cases before implementation.
- [ ] 2.2 Implement deterministic photo detection, straightening and separate-document creation; verify both scan tests. Preserve the source and report detection failure; refuse ambiguous selections.
- [ ] 2.3 Implement staged flattened outputs and selection failure semantics; verify scan failure and ambiguity tests.

## 3. Integration

- [ ] 3.1 Register the menu entries and refresh catalogue expectations; verify the menu and catalogue tests.
- [ ] 3.2 Review ROADMAP.md and PARITY.md, update only shipped coverage while retaining other #619 work, and archive this change when complete; verify the tracker entries and OpenSpec checks.
