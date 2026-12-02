# Tasks

## 1. Tests

- [x] 1.1 Add the planned Qt cases, including end-to-end Alt-click through painting and layer shortcut collisions in `tst_mixer_brush`.
- [x] 1.2 Add the planned sampled-load, bounded-work and bristle Rust cases and map the existing regressions in the test plan.

## 2. Sampled loads

- [x] 2.1 Carry bounded tip-local sampled pigment across the app bridge and Mixer strokes, preserve alpha and existing pickup semantics.
- [x] 2.2 Wire the default-off solid option, sampling gesture, and load/clean replacement.
- [x] 2.3 Seed ordinary and bristle deposits from the load, and preserve load through subsequent strokes.

## 3. Shortcuts and integration

- [x] 3.1 Implement canvas-scoped digit, Shift-digit, Alt+Shift-digit, and quick 00 shortcuts.
- [x] 3.2 Review ROADMAP.md and PARITY.md and update coverage for #540; correct conflicting documentation.
- [x] 3.3 Review the source and address the confirmed findings.
- [x] 3.4 Run the test-plan cases and required build, formatting and verification gates when authorized; fix any failures.
- [x] 3.5 Review ROADMAP.md and PARITY.md again and archive this change after verification.
