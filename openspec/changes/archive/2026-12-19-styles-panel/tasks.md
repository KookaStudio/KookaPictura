# Tasks

## 1. Codec

- [x] 1.1 Add `encode_asl` (version 2 `8BSL`, deduped patterns block, padded records) and export it.
- [x] 1.2 Add `.asl` export tests: round trip, shared patterns, non-style entry.

## 2. App bridge

- [x] 2.1 Add `layer_style/presets.rs`: multi-layer replace/append apply as one history state, built-in default styles, thumbnails.
- [x] 2.2 Route `.asl` through `preset_encode_set`, add the Styles defaults to the preset store and the `.asl` save filter.
- [x] 2.3 Rust tests for merge, refusal, pattern embedding, defaults, thumbnails and the `.asl` set round trip.

## 3. Qt shell

- [x] 3.1 Add `StylesPanel` (list, display modes, footer, apply, Shift/Alt clicks, create/rename/delete, library commands) replacing the placeholder.
- [x] 3.2 Implement the `stylesPanel` menu entries and the discovered-library list.
- [x] 3.3 Accept the style-preset drag on Layers rows and on the canvas.
- [x] 3.4 Add `tst_styles_panel`.

## 4. Integration

- [x] 4.1 Update PARITY.md, ROADMAP.md and the parity-gap register; open the follow-up issues.
- [x] 4.2 Build, run the tests and gates, validate OpenSpec, archive the change.
