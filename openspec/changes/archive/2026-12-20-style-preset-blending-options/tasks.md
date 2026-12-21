# Tasks

## 1. Codec

- [x] 1.1 Replace `Payload::Style(ActionDescriptor)` with a style payload carrying optional `Lefx` and `blendOptions` descriptors.
- [x] 1.2 Read and write `blendOptions` in `.asl` and in native style presets; keep legacy native effects-only decoding.
- [x] 1.3 Add `StyleBlendOptions` parsing/authoring for the published `blendOptions` fields.
- [x] 1.4 Add codec tests: `.asl` blendOptions round trip, blend-only ASL, native round trip and legacy decode.

## 2. Render

- [x] 2.1 Make `clear_layer_style` reset every Blending Options field to its default.
- [x] 2.2 Add a render helper to apply typed Blending Options to a layer and expose customized-blending detection.
- [x] 2.3 Add render tests for clear reset and applied options.

## 3. App bridge

- [x] 3.1 Update `StylePreset` decode/apply for optional effects and Blending Options with replace/append rules.
- [x] 3.2 Update preset authoring for Include Layer Effects / Include Layer Blending Options and blend-only layers.
- [x] 3.3 Add `layer_style_has_blending`; regenerate `verb_manifest.tsv`.
- [x] 3.4 Add Rust tests for apply replace/append/effects-only, authoring both flags, blend-only creation and `.asl` round trip.

## 4. Qt shell

- [x] 4.1 Add shared `NewStyleDialog` and route Styles panel and Layer Style dialog New Style through it.
- [x] 4.2 Update Create New Style / Clear enablement for customized Blending Options.
- [x] 4.3 Update `tst_styles_panel` and `tst_layer_style` with dialog, apply, drag, clear and Styles-page tests.

## 5. Integration

- [x] 5.1 Update PARITY.md and ROADMAP.md.
- [x] 5.2 Build, run tests and gates, validate OpenSpec, archive the change.
