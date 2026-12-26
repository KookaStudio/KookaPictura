# Tasks

## 1. Model and storage

- [x] 1.1 Add `CharacterRun`, the `runs` fields, and `normalize_runs` to pictura-core.
- [x] 1.2 Read every style run from EngineData.
- [x] 1.3 Write every style run, keeping unmodelled keys and adding faces to `FontSet`.

## 2. Rendering

- [x] 2.1 Lay out, wrap, and paint mixed horizontal type in `type_runs.rs`.
- [x] 2.2 Place the caret, baselines, overflow, and decorations from the same glyphs.
- [x] 2.3 Use them for outlines and the type mask; rasterize mixed type in PDF.
- [x] 2.4 Carry runs through layer replacement, conversion, and named styles.

## 3. App

- [x] 3.1 Carry runs across the type bridge.
- [x] 3.2 Add `TypeStyleRuns` and keep it in step with the edited text.
- [x] 3.3 Apply options bar and Character panel changes to the selection, the caret, or the layer.
- [x] 3.4 Show differing attributes as blank fields.
- [x] 3.5 Record and replay runs in type actions.

## 4. Verification

- [x] 4.1 Add the tests in `test-plan.md`; build and run the fast gate.
- [x] 4.2 Update ROADMAP.md and PARITY.md (the parity-gap register has no entry for this), then archive.
