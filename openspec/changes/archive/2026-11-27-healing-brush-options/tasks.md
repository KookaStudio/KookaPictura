# Tasks

## 1. Tests

- [x] 1.1 Write Qt coverage `tst_healing_options::controls`, `patternSource`, `patternFailure`, `cloneSourcePrecedence`, `unsupportedDepth`, `unsupportedNativeOptions`, `sourceLimit`, `spotSampleAll`, `sampleScopes`, `alignedStrokes`, `sourceCompatibility`, `deeperSourceRefuses`, `sourceLifetime`, `replacedSourceRefuses`, and `sampleThenPaint` as specified in the test plan.
- [x] 1.2 Write engine and bridge coverage `pictura-paint::healing_blend_modes`, `spot_blend_mode_applies_to_rebuilt_margin`, `healing_native_channels`, `healing_selection_and_alpha`, `healing_selection_boundary`, and `pictura-app::healing_source_limit` as specified in the test plan.

## 2. Healing behavior

- [ ] 2.1 Integrate #537 source transform, retain same-mode cross-document sources safely until closure, and preserve #536 Alt precedence; cover via `cloneSourcePrecedence` and `sampleThenPaint`.
- [x] 2.2 Wire separate options, sampling scope, adjustment exclusion, pattern source and Spot sampling; cover via the options and sampling tests.
- [x] 2.3 Apply blend modes and Replace edge behavior and respect selection in solver boundary conditions and transparency; cover via `healing_blend_modes` and `healing_selection_and_alpha`.
- [x] 2.4 Process native 8-bit color channels, refuse unsupported depth and incompatible sources; cover via `healing_native_channels`, `unsupportedDepth`, and `sourceCompatibility`. Refuse normalized/retained native layers without mutation. Record the source-size, native composite/mode and grayscale cross-document refusals as parity gaps until their mappings are established.
- [x] 2.5 Isolate brush changes from the shared healing helper or cover its Patch, Content-Aware Move and Red Eye callers if it changes.

## 3. Integration

- [x] 3.1 Review ROADMAP.md and PARITY.md and update feature coverage and linked remaining gaps; inspect both trackers for consistency.
- [ ] 3.2 Complete test-plan coverage and archive the OpenSpec change after review; run the project checks when the user permits verification.
