# compositing/moved-layer-effect-passes Specification

## Purpose
Lets a moved styled pixel layer replay its cached effect passes, shifted by the
move, instead of rebuilding every effect, without changing any composite pixel.

## Requirements

### Requirement: A moved layer replays its effect passes translated

For a plain pixel layer whose effects read no document position, the renderer
SHALL key its whole-layer effect passes on the layer's size, content and
style rather than its origin, and SHALL replay passes built at another origin
shifted by the offset between the two origins, without rebuilding them. Reuse
SHALL apply only when the layer's rectangle grown by the effects' reach lies
inside the canvas both at the origin the passes were built at and at the
origin they are replayed at; otherwise the passes SHALL be keyed on the
layer's position and rebuilt. The composite MUST be byte-identical to the
composite with freshly built passes.

A layer SHALL NOT be eligible when it is not plain pixels (a group, type,
smart object, fill or adjustment layer), when Transparency Shapes Layer is
off, when it has a filling vector mask, or when an enabled effect reads document position: a Gradient Overlay or
gradient Stroke not aligned with the layer, a Bevel texture not linked with
the layer, a pattern Overlay or pattern Stroke, or a drop shadow, inner
shadow, outer glow or inner glow with non-zero Noise.

#### Scenario: A moved layer reuses its passes [mlp_whole]

- **WHEN** a styled pixel layer with drop shadow, outer and inner glow, inner
  shadow, satin, colour overlay, aligned gradient overlay, stroke and bevel
  with a linked texture is composited, moved by several offsets that keep its
  grown rectangle inside the canvas, and composited after each move
- **THEN** no move builds its passes again, and every composite is
  byte-identical to the composite of the moved document with an empty cache

#### Scenario: A move that meets the canvas edge rebuilds [mlp_edge]

- **WHEN** the same layer is moved so that its rectangle grown by the reach
  crosses the canvas edge, and moved back inside
- **THEN** the move to the edge builds its passes, and each composite is
  byte-identical to the composite with an empty cache

#### Scenario: Document-anchored effects rebuild [mlp_anchored]

- **WHEN** a styled layer whose only document-anchored input is, in turn, an
  unaligned gradient overlay, an unlinked bevel texture, or drop shadow noise,
  is moved inside the canvas
- **THEN** the move builds its passes, and the composite is byte-identical to
  the composite with an empty cache

#### Scenario: A vector-masked layer rebuilds [mlp_vector_mask]

- **WHEN** a styled pixel layer with a filling vector mask is moved inside the
  canvas, leaving the mask's path in place
- **THEN** the move builds its passes, and the composite is byte-identical to
  the composite with an empty cache

### Requirement: A moved layer's pass blocks sit on its own grid

When an eligible layer is served from pass blocks, the blocks SHALL lie on a
512 px grid anchored at the layer's origin, clipped to the canvas. A block
whose rectangle grown by the effects' reach lies inside the canvas SHALL be
keyed on its rectangle relative to the layer and replayed shifted after a
move; any other block SHALL be keyed on its document rectangle. A move by any
offset SHALL rebuild only blocks whose grown rectangle does not lie inside the
canvas at the new origin or did not at the old one, and the composite MUST be
byte-identical to the composite with whole-layer passes.

#### Scenario: A moved layer rebuilds only its edge blocks [mlp_blocks]

- **WHEN** a large styled layer served from blocks is composited over the
  whole canvas, moved by an offset that is not a multiple of the block size,
  and composited again
- **THEN** the second composite builds exactly the blocks whose grown
  rectangle is not inside the canvas at the new origin or was not at the old
  one, and the output equals the whole-layer composite of the moved document

#### Scenario: Moving a large styled layer stays responsive [mlp_feel]

- **WHEN** a 13583×5417 RGB document whose full-canvas layer carries eight or
  more effects has the layer moved with the Move tool and nudged with the
  arrow keys in the windowed app
- **THEN** each release and nudge redraws without rebuilding the effects of
  the layer's interior

### Requirement: A styled layer's nudge refreshes only its damage

An arrow-key nudge (`translate_layer`) and a live control-server move
(`move_preview`) of a layer with effects SHALL refresh only the move's damage,
the union of the moving layers' paint bounds before and after the move,
rather than the whole document. The result MUST leave no pixel of the old
effects behind.

#### Scenario: A nudge damages the old and new paint bounds [mlp_nudge]

- **WHEN** a small layer with a drop shadow on a large document is nudged
  with `translate_layer`, and moved live with `move_preview`
- **THEN** every damaged region lies inside the union of the layer's paint
  bounds before and after, and the composite shows the shadow at its new
  place and the background where it was
