# Proposal: smart-filter-shadow-highlight

## Why

CS6 applies Image > Adjustments > Shadows/Highlights to a Smart Object as a
Smart Filter (the Help: "you can apply the Shadow/Highlight and Variations
adjustments as Smart Filters"). #984 greys every adjustment out on a Smart
Object, so Shadows/Highlights cannot reach one (#996). Variations is split out
to #1859 and #1860, because Pictura does not have Variations yet.

## What Changes

- Shadows/Highlights is enabled on an embedded Smart Object at 8 and 16 bpc.
  Its dialog previews on the live chain, and OK appends one non-destructive
  "Shadows/Highlights" Smart Filter. A selection becomes the filter mask, as
  it does for a filter.
- The Pictura-only generic record (PTFL) gains an adjustment step: kind
  `shadows-highlights`, with the eleven Shadows/Highlights parameters as its
  slots. The record renders through the same adjustment the destructive
  command uses.
- Double-clicking the row, or Edit Smart Filter…, reopens the
  Shadows/Highlights dialog prefilled. CS6's notice comes first when filters
  are stacked above it. OK replaces the entry in place.
- The other Image > Adjustments stay disabled on a Smart Object.

## Capabilities

### New Capabilities

- `imaging/smart-filter-shadow-highlight`: Shadows/Highlights as a Smart
  Filter: apply, preview, the record's adjustment step, and re-edit.

### Modified Capabilities

- `imaging/smart-filter-apply`: Image > Adjustments stay disabled on a Smart
  Object, except Shadows/Highlights.

## Impact

`pictura-core` (`ShadowsHighlightsParams` slots), `pictura-render`
(`smart_filter`, `smart_filter_apply`), `pictura-app` (`smart_apply`,
`image_adjust`, `layers_smart_filters`, `menu_adjust.cpp`,
`menu_filter.cpp`, `panel_host_build.cpp`, `adjustment_dialog.cpp`),
`ROADMAP.md`, `PARITY.md`, `docs/05-layers/smart-filters.md`, and
`docs/dev/doc-code-parity-gaps.md`. Closes #996.
