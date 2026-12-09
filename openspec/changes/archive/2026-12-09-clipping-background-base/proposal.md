# Proposal

## Why

Photoshop lets a layer clip to the Background, and users commonly clip an
adjustment layer to a flattened image this way. The Background invariants from
#717 also made the Background ineligible as a clipping base, so
**Layer > Create Clipping Mask** is disabled for an adjustment layer directly
above a Background even though the adjustment and Layers panel contracts allow
clipping eligible adjustment layers (#1674). The eligibility predicate and the
stack invariants both enforce the over-restriction.

## What Changes

- A Background layer becomes a valid clipping base. The Background itself stays
  unclippable, stays bottom-most, and remains the only Background.
- A clipped run directly above the Background stays clipped after stack edits;
  it is no longer released by normalization.
- The engine predicates (`can_create_clipping_mask`,
  `LayerStack::set_clipping`/`insert`) and the stack well-formedness check stop
  rejecting a Background base.
- A requested clipping mask above the Background keeps its flag instead of being
  dropped on insertion.
- Add engine and Qt coverage for an adjustment layer clipped to a regular raster
  base and to a Background, including menu/row/Properties agreement, release,
  undo, and the disabled no-base case.

## Capabilities

### New Capabilities

None.

### Modified Capabilities

- `compositing/clipping-masks`: the Create/Release eligibility allows a
  Background base, the new-layer rule keeps a clip above the Background, and the
  reorder/removal requirement keeps a run above the Background clipped.

## Impact

- `crates/pictura-core/src/layer_stack.rs` — well-formedness, `insert`,
  `set_clipping`, and `normalize`.
- `crates/pictura-render/src/document_ops/layer_ops/clipping.rs` — eligibility
  and the regression tests.
- `crates/pictura-render/src/damage.rs` — a clipped layer above a Background is
  bounded by the Background's influence.
- `crates/pictura-app/cpp/tests/` — Qt coverage for the adjustment surfaces.
- `openspec/specs/compositing/clipping-masks/spec.md` — merged on archive.
