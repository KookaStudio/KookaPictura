# Design

## Context

The canvas mask document is the editing window over a stored Smart Filter coverage plane. Raster and filter masks use different target paths and share the thumbnail indicators.

## Decisions

- Retain the union of the edited region and existing nonempty coverage bounds on expansion, padding with the original exterior value. Copy the old coverage first, then write the dirty region from the editing window.
- Route bypass through the existing codec setter so the preserved descriptor and typed mask agree. Reuse the Layers delegate's disabled cross and the row's disabled role.
- Use the owning layer selection for context and reserve each thumbnail's active indicator for that thumbnail's own edit target.

## Risks

Prepare replacement coverage before publishing it so invalid extents or refused allocations preserve the original layer.
