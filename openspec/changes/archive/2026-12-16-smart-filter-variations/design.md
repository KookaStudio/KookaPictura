# Design: smart-filter-variations

## The record

A Variations Smart Filter is a PTFL record (`smart-filter-apply`) holding a
single non-gallery step. The step's kind is `variations`, and its thirteen
slots are the dialog's 13-double value vector:

| Slot | Parameter |
|---|---|
| 0–2 | shadows colour red, green, blue |
| 3 | shadows lightness |
| 4–6 | midtones colour red, green, blue |
| 7 | midtones lightness |
| 8–10 | highlights colour red, green, blue |
| 11 | highlights lightness |
| 12 | saturation |

`VariationsParams::{to_slots, from_slots}` in `pictura-core` own this order.
`from_slots` returns `None` for the wrong arity or for invalid values
(`is_valid`: every value finite and in `-100..=100`). The codec is unchanged: a
step is still a kind plus doubles, and the version stays 1. An older build reads
the record but cannot decode the step, so it falls back to the proxy.

## Rendering

`pictura-render::adjustment_step` maps the `variations` step to
`Adjustment::Variations`. `decode_smart_filter` already maps a one-step,
non-gallery adjustment record to `SmartFilterOp::Adjustment`, and `apply_op`
renders it on the same scratch layer through `apply_adjustment_region_with_native`.
The chain gains a mode-aware entry point,
`apply_smart_filter_chain_in_mode`, so a Grayscale document passes
`ColorBalanceMode::Grayscale` as the destructive path does; the existing
`apply_smart_filter_chain` delegates with `ColorBalanceMode::Rgb`. The filtered
source cache key includes the document's colour mode.

`smart_filter_record` names a Variations record "Variations" (Variations is
outside the adjustment catalogue, so its `AdjustmentKind` is `None`).

## App routing

- `smart_apply::smart_adjustment_kind` accepts `variations` as well as
  `shadows-highlights`.
- `smart_apply::adjustment_step` maps `Adjustment::Variations(params)` to the
  `variations` step with `params.to_slots()`.
- `image_variations::run` routes preview and commit to the Smart Filter chain
  when the active layer is a Smart Object, mirroring `image_adjust::run`. The
  commit records one "Variations" history state and leaves Last Filter alone.
- `menu_adjust.cpp`: Variations uses the Smart-capable readiness check, so an
  embedded 8-bpc Smart Object enables it; its existing 8-bit rule still applies.

## Re-edit

`edit_kind` keeps returning 5 for a record whose single step is an adjustment.
`menu_filter.cpp`'s code-5 branch recognizes the `variations` kind and opens
`VariationsDialog` with the stored slots as its initial values instead of the
generic adjustment dialog. `VariationsDialog` accepts an optional 13-double
initial vector, fills its three bands and saturation from it, and previews
immediately when reopening so the chain up to the edited entry is shown. OK
replaces the entry in place through the existing `smart_commit` edit state;
Cancel restores the chain.

## Not in scope

- Photoshop interop: Photoshop shows the row but does not render a PTFL record,
  the same as the other generic entries.
- Per-filter blend mode and opacity, and the white filter mask without a
  selection.
