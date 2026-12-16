# Proposal: smart-filter-variations

## Why

CS6 applies Image > Adjustments > Variations to a Smart Object as a Smart
Filter. #1859 shipped Variations as a destructive 8-bit adjustment, and #996
built the Smart Filter apply path for Shadows/Highlights. Variations still
cannot reach a Smart Object (#1860).

## What Changes

- Variations is enabled on an embedded Smart Object in an 8-bpc document. Its
  dialog previews on the live Smart Filter chain, and OK appends one
  non-destructive "Variations" Smart Filter. A selection becomes the filter
  mask, as it does for a filter.
- The Pictura-only generic record (PTFL) gains a `variations` adjustment step:
  the thirteen dialog values as slots. The record renders through the same
  adjustment the destructive command uses, including Grayscale handling.
- Double-clicking the row, or Edit Smart Filter…, reopens the Variations dialog
  prefilled. OK replaces the entry in place.
- The other Image > Adjustments stay disabled on a Smart Object.

## Capabilities

### New Capabilities

- `imaging/smart-filter-variations`: Variations as a Smart Filter: apply,
  preview, the record's adjustment step, and re-edit.

### Modified Capabilities

- `imaging/image-variations`: the command stays 8-bit only and dialog-only, and
  is now enabled on an embedded 8-bpc Smart Object as a Smart Filter.
- `imaging/smart-filter-apply`: Image > Adjustments stay disabled on a Smart
  Object, except Shadows/Highlights and Variations.

## Impact

`pictura-core` (`VariationsParams` slots), `pictura-render` (`smart_filter`,
`smart_filter_apply`), `pictura-app` (`smart_apply`, `image_variations`,
`menu_adjust.cpp`, `menu_filter.cpp`, `variations_dialog`), `PARITY.md`,
`ROADMAP.md`, `docs/04-image-ops/adjustments/variations.md`,
`docs/05-layers/smart-filters.md`, and `docs/dev/doc-code-parity-gaps.md`.
Closes #1860.
