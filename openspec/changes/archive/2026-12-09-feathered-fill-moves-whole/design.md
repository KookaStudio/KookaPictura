# Design: feathered-fill-moves-whole

## Rule

Adobe's rule is closed. The approximation: the Move tool moves the whole layer
when every pixel the layer shows on the canvas (alpha above zero) has selection
coverage above zero and at least one has coverage below full. A full cover
cuts exactly the pixels a layer move takes, so it keeps the existing cut and
its hand-off of selected pixels to another document. For a fill made through the same selection that is always
true, and a cut of a partial selection (the common case) is unchanged. Pixels
off the canvas are not checked, because the recording shows a layer that had
left the canvas in part still moving whole. A group, a masked layer, a type or
shape layer, or a mask edit target never qualifies.

## Where

- `pictura_render::selection_reaches_layer` scans the layer's on-canvas rows
  against the selection and stops at the first uncovered pixel, so a partial
  selection costs a few rows.
- `PictureViewRust::selection_reaches_target` applies the target rules;
  `move_carries_selection` reads the live selection.
- The Move tool asks `move_carries_selection` at press and takes the whole-layer
  path, offsetting the selection outline during the drag. `commit_move`
  re-checks before moving and stores the translated selection before the
  history capture, so one state holds both.
- `move_selection_content` (the selection-tool Ctrl drag) checks the drag's
  origin selection and translates the layer instead of cutting.
