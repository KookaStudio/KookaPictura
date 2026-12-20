# Tasks

## 1. Tests

- [x] 1.1 Add the Shape and Pen picker/draw tests and the tool-options persistence rows.
- [x] 1.2 Reuse the existing Rust style-preset pattern-embedding test for the carried-pattern path.

## 2. App bridge

- [x] 2.1 Expose `apply_style_preset_to_layer` and apply `ShapeSpec.style_preset` in `shape_add_layer`.
- [x] 2.2 Add the `style` parameter to `shape_add_work_path_layer` and apply it before recording.

## 3. Qt shell

- [x] 3.1 Add `StylePresetButton` and register it in `cmake/sources/panels.cmake`.
- [x] 3.2 Add the picker to the Shape and Pen/Freeform Pen options pages, with Shape-mode visibility and option sync.
- [x] 3.3 Persist `stylePreset` in `ShapeOptions` and `PenOptions`, pass it to shape creation, and apply it in the Shape and Pen handlers.

## 4. Integration

- [x] 4.1 Update ROADMAP.md, PARITY.md and the parity-gap register.
- [x] 4.2 Build, run the tests and gates, validate OpenSpec, archive the change.
