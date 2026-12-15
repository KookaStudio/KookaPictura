# Design: smart-filter-shadow-highlight

## The record

A Shadows/Highlights Smart Filter is a PTFL record (`smart-filter-apply`)
holding a single step. The step's `Kind` is `shadows-highlights`, and its
`Prms` are the eleven parameters in a fixed order:

| Slot | Parameter |
|---|---|
| 0 | shadows amount |
| 1 | highlights amount |
| 2 | shadows tonal width |
| 3 | shadows radius |
| 4 | highlights tonal width |
| 5 | highlights radius |
| 6 | brightness |
| 7 | color correction |
| 8 | midtone contrast |
| 9 | black clip |
| 10 | white clip |

`ShadowsHighlightsParams::{to_slots, from_slots}` in `pictura-core` own this
order. `from_slots` returns `None` for the wrong arity or for invalid values
(`is_valid`). The step always carries the local options; the legacy pointwise
form is never authored.

The codec is unchanged: a step is still a kind plus doubles, and the version
stays 1. An older build reads the record but cannot decode the step, so it
falls back to the proxy, as it does for any unknown kind.

## Rendering

`SmartFilterOp` gains `Adjustment(Box<Adjustment>)`. `decode_smart_filter`
maps a one-step, non-gallery record of an adjustment kind to it. A gallery
record never holds an adjustment step: a gallery with one decodes to `None`.
The op renders on the same scratch layer that `apply_filters` uses, through
`apply_adjustment_region_with_native` over the whole layer, with no mask. So
the result equals the destructive command on the same pixels.

`smart_filter_record` names the record after the adjustment catalogue's title
("Shadows/Highlights") for an adjustment step, and after the filter
catalogue's label otherwise.

## App routing

- `smart_apply::adjustment_step(&Adjustment) -> Option<FilterStep>` maps a
  local Shadows/Highlights adjustment to its step. Any other adjustment gives
  `None`. That is the single place that decides which adjustments are
  smart-capable.
- `smart_refusal` accepts a smart-capable adjustment kind as well as a
  filter kind.
- `image_adjust::run` (the dialog's synchronous preview fallback) and
  `image_adjust_apply_start` route to `smart_preview` / `smart_commit` when the
  target is a Smart Object. The async preview start already refuses a Smart
  Object (`pixel_filter_target`), so the dialog falls back to the synchronous
  path. The commit returns before any job starts, so `filter_commit_running`
  is false and `filter_commit_finish` reports success, as for a filter.
  `last_filter` is not touched: Last Filter repeats filters only.
- `menu_adjust.cpp`: the Smart Object gate becomes
  `!filter_target_smart(view) || adjustment_smart_capable(kind)`. The
  existing 8/16-bpc rule for Shadows/Highlights still applies.

## Re-edit

`edit_kind` gains code 5, for a record whose single step is an adjustment.
`edit_begin` accepts it. The existing `layer_smart_filter_kinds` and
`layer_smart_filter_params` read the step back, and
`image_adjustment_from_slots` turns its slots into the dialog block
(`encode_shadows_highlights_local` + `to_block`). `panel_host_build.cpp` routes code 5 to `editSmartFilter`.
`MenuRegistrar::editSmartFilter` shows the stacked-filters notice, calls
`smart_filter_edit_begin`, and runs `runAdjustmentDialog` with the stored
block. `runAdjustmentDialog` takes an optional initial block. While the edit
is open, `smart_preview` and `smart_commit` already truncate the chain and
replace the entry in place.

## Not in scope

- Variations (#1859, #1860).
- Photoshop interop: Photoshop shows the row but does not render a PTFL record,
  the same as the other generic entries.
