# Tasks

## 1. Scenario coverage

- [x] 1.1 Add generated projection and image fixtures and the render tests `photomerge_planar_layouts`, `photomerge_matches_chain`, `photomerge_renders_projected_layouts`, `photomerge_auto_chooses_one_layout`, `photomerge_rejects_bad_registration`, `photomerge_blend_masks_are_optional`, `photomerge_checks_output_bounds` and `photomerge_caps_seam_grid` as specified in the test plan.
- [x] 1.2 Add the worker tests `photomerge_applies_independent_lens_corrections`, `photomerge_refuses_unadmitted_sources`, `photomerge_refuses_unadmitted_output`, `photomerge_decoder_refusal_and_shape_change` and `photomerge_cancels_mid_worker_and_releases_memory` with deterministic profile, decoder and memory admission fixtures.
- [x] 1.3 Add and register `tst_photomerge` with `dialogDefaults`, `sourceOrdering`, `layeredPsdRoundTrip`, `closeDirtyPanorama` and `cancelBeforePublish`. Use a controlled job barrier for cancellation and keep generated input files under the test temp directory.

## 2. Source preflight and correction

- [ ] 2.1 Resolve ordered sources off-thread and reuse the shared bounded JPEG/PNG probe and decoded-size validation. Apply checked limits for directory enumeration, regular file input and total decoded pixels. Verify with `sourceOrdering` and `photomerge_refuses_unadmitted_sources`.
- [ ] 2.2 Normalize admitted inputs into RGB plus alpha and apply independent selected lens corrections per source before matching. Surface named skips and verify with `photomerge_applies_independent_lens_corrections`.

## 3. Panorama planning and rendering

- [ ] 3.1 Share Auto-Align's bounded feature and model estimation primitives. Build a deterministic overlap tree, implement the six layouts and reject unfit geometry. Verify with the planar, chain, projected, Auto and bad-registration tests and the existing Auto-Align suite.
- [ ] 3.2 Bound and rebase the warped output before resampling. Share the Auto-Blend panorama mask stage with a capped work grid, protect full-resolution alpha coverage, and build a layer-only result. Verify with the output bounds, seam-grid and optional blend tests and the existing Auto-Blend suite.
- [ ] 3.3 Admit peak memory for decode, matching, warped output, masks and handoff. Verify refusal before allocation and reservation release with the worker admission tests and `cancelBeforePublish`.

## 4. Command integration

- [ ] 4.1 Add the Qt dialog, extend the existing Auto-Align bridge with a separate worker implementation, and enable the real File > Automate command, keeping the catalogue and its fixture in sync. Verify `dialogDefaults` and `sourceOrdering`.
- [ ] 4.2 Present progress and errors, and publish one new modified and unsaved document through normal view installation after the last cancellation check. Verify `layeredPsdRoundTrip`, `closeDirtyPanorama` and `cancelBeforePublish` through the public entry point.
- [ ] 4.3 After the full source review, run the focused Rust and offscreen Qt suites. Record the approved approximation and remaining coverage gaps in the feature trackers before archiving.
