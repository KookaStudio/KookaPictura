# Design

## Engine

`move_layer_effects(doc, source, effect, target, copy) -> bool` in
`layer_style_drag.rs`, a sibling of `layer_style_commands.rs`:

- `effect` is a panel effect key (`dropShadow`, `dropShadow#1`, ...) or empty
  for the whole Effects bar.
- Source and target must differ, resolve, and pass `styleable` (not a group,
  not the Background). A target with Lock All set is refused, as the spec
  excludes locked layers.
- **One effect.** Read the source instance through `effect_slot` /
  `effect_instance`. On the target, replace the first instance of that type
  (`replace_instance(.., 0, ..)`) or append it to `style_items`, then
  `write_style`. A move then deletes the instance from the source through the
  same path `edit_layer_style_instances(.., "delete")` uses, so a moved
  repeat instance closes its gap and an emptied style drops its block.
- **Effects bar.** Clone the source's `lfx2` / `lmfx` / `lrFX` blocks onto the
  target, replacing the target's own (as `paste_layer_style` does, but without
  the Blending Options). A move then clears the source's effect blocks.
- Returns false and leaves the document untouched when nothing applies, so the
  bridge records no empty history state.

## Bridge

`layer_effects_drop(source, effect, target, copy) -> bool` wraps the call in
one `edit(label, ..)` returning `Edit::Full` on change. Labels are `Move
Effects` / `Copy Effects`.

ponytail: CS6's exact History label for an effect drag is unverified.

A canvas drop resolves its target with the existing `auto_select_layer(view, x,
y, false)` hit test (topmost visible layer with pixels at the point) before the
same call.

## Shell

- `dragPathsForStart()` also returns an `/@fx` or `/@fx/<key>` path. A drag
  from an effect path carries `application/x-pictura-layer-effect` (path plus
  the source view address, as the layer MIME does) instead of
  `kLayerMimeType`.
- Over the tree, an effect drag highlights the whole row of the owning target
  layer (no above / below band); the owning layer is the path before `/@`. The
  source layer's own rows and layers that cannot take a style refuse the drop.
- Copy vs move is read from `Alt` at the drop (`event->modifiers()`), and the
  drop action is set to Copy or Move to match.
- `FileDropRouter` gets `routeEffectDrag`: it accepts the effect MIME only
  over the canvas of the source document; another document refuses it
  (cross-document effect drops are out of scope).
