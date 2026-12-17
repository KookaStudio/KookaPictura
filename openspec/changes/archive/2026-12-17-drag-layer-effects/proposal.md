# Proposal

## Why

Issue #692: CS6 lets you drag one layer effect, or a layer's whole Effects bar,
from one layer to another in the Layers panel to move it, and `Alt`-drag to
copy it. Dropping effects on the canvas applies them to the topmost layer with
pixels under the pointer (`docs/05-layers/layer-styles.md`, "Copying, scaling,
converting, presets", and the UI-surface row "Layers panel > effect row").
Today only Copy / Paste / Clear Layer Style exist; effect rows do not drag.

## What Changes

- An effect row (`<layer>/@fx/<effect>`) and the Effects bar (`<layer>/@fx`)
  become drag sources, under their own MIME type so a drag is never confused
  with a layer reorder or a cross-document layer copy.
- Dropping on any row of another layer that can carry a style moves the
  effects; holding `Alt` at the drop copies them and leaves the source intact.
- One effect replaces the target's effect of the same type (its first instance
  when the target has several) or is added when absent. The Effects bar
  replaces the target's whole effect set. Blending Options never travel with a
  drag; Copy / Paste Layer Style stays the way to carry them.
- Dropping on the canvas of the same document targets the topmost visible layer
  with pixels at the drop point, with the same move / copy rules.
- Every accepted drop records exactly one history state, covering both the
  source and the target.

## Capabilities

### Modified Capabilities

- `ui/layers-panel`: effect rows and the Effects bar drag to move or copy
  effects between layers and onto the canvas.

## Impact

- Engine: `move_layer_effects` in
  `crates/pictura-render/src/document_ops/layer_ops/` (new file
  `layer_style_drag.rs`), with Rust tests.
- Bridge: one `PictureView` invokable in
  `crates/pictura-app/src/cxxqt_object/layer_style/`.
- Shell: drag start / drop in `panels/layers_panel_model.h` and
  `panels/layers_panel_menu.cpp`; a canvas branch in `file_drop_router.cpp`.
- Tests: `tst_layers_effect_drag` cases.
- No codec or document-format change: effects stay `lfx2` descriptor items.
