## MODIFIED Requirements

### Requirement: A Move works at the size of what it moves

The Move tool's moving image for a single pixel layer SHALL cover only the
layer's visible pixels and SHALL read the layer's planes without materializing
a banded plane whole. A cached preview SHALL be placed where the moved layer's
pixels are. The commit SHALL damage, for a pixel layer without effects that is
not a group or an adjustment, only its visible pixels before and after the
move. For a layer with effects the commit SHALL damage the layer's painted
bounds, its rect with its effect reach and its clipped run, before and after
the move, so that no effect pixel is left at the old position.

#### Scenario: A bounded read is the crop of the whole [mmb_bounded_read]

- **WHEN** a canvas-sized layer with a patterned opaque mark is read whole and
  over the mark's box, and a layer whose banded planes have diverged from
  history is read over the box
- **THEN** the box read equals the crop of the whole read, a box outside the
  layer reads nothing, and no plane is left with a materialized copy

#### Scenario: A painted mark moves at its own size [mmb_mark_move]

- **WHEN** a 40×40 mark is filled on a new canvas-sized layer of an 800×600
  document, moved by (30, 20), and pressed again
- **THEN** the moving image is 40×40 at the mark, the commit's damage is at
  most 80×80, the mark shows at its new place, and the cached preview sits at
  the moved mark

#### Scenario: The damage is the mark before and after [mmb_damage]

- **WHEN** a canvas-sized layer with a mark is translated, and a fully opaque
  layer is translated
- **THEN** the first damage is the mark's box before and after, and the second
  is the layer's rect before and after

#### Scenario: A drop shadow's reach is damaged before and after [mmb_effect_damage]

- **WHEN** a pixel layer with a drop shadow offset beyond its rect is moved
- **THEN** the commit's damage contains the layer's painted bounds before and
  after the move, and the recomposited canvas equals a full recomposite of the
  moved document
