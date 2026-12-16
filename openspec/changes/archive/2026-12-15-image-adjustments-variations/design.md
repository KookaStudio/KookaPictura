# Design: image-adjustments-variations

## Approximation model

Adobe's Variations kernel is closed, so the engine ships a documented
behavioural approximation. `VariationsParams` holds three tonal bands
(`shadows`, `midtones`, `highlights`) plus a global `saturation`:

```rust
pub struct VariationsBand {
    /// Signed RGB colour shift in percent, each component -100..=100.
    pub color: [f64; 3],
    /// Signed lightness shift in percent, -100..=100.
    pub lightness: f64,
}
pub struct VariationsParams {
    pub shadows: VariationsBand,
    pub midtones: VariationsBand,
    pub highlights: VariationsBand,
    /// Signed global saturation shift in percent, -100..=100.
    pub saturation: f64,
}
```

For each pixel, the kernel computes Rec.601 luma `Y` and the shared overlapping
band weights `[shadows, midtones, highlights]` (`band_weights`, the same
parabola windows as Color Balance). Each band contributes its colour shift and
an equal-channel lightness shift, weighted by its band weight and scaled by
`255 / 100`. In `ColorBalanceMode::Grayscale`, colour shifts are ignored and
only lightness is applied, so a Grayscale document does not acquire a cast.
After the band shifts, `saturation` scales chroma about luma by
`1 + saturation / 100`; `-100` is neutral gray and a neutral pixel is
unchanged. Output is clamped to `0..=255` and rounded. All-zero parameters are
an exact identity. Non-finite or out-of-range values are rejected with
`AdjustError::InvalidParams` before any pixel is touched. Alpha is untouched.

The dialog's six colour directions are complementary channel vectors in
percent steps:

| Button | RGB delta |
|---|---|
| More Green | `[0, +1, 0]` |
| More Yellow | `[0, 0, -1]` |
| More Cyan | `[-1, 0, 0]` |
| More Red | `[+1, 0, 0]` |
| More Blue | `[0, 0, +1]` |
| More Magenta | `[0, -1, 0]` |

The Fine–Coarse slider (`1..=10`, default `5`) is the per-click increment in
percent. A click adds the selected direction to the active tone band, or
changes `saturation` by ±step when Saturation is selected. Lighter / Darker add
±step to the selected band's lightness (in Saturation mode the two thumbnails
become Less Saturated / More Saturated). Values clamp to `-100..=100`.

## Availability and scope

Variations is a destructive, dialog-only command like Match Color and Replace
Color: no adjustment-layer entry, no Adjustments-panel tile, no PSD encoding,
and `apply_native` refuses it. The command is enabled only at 8 bpc in
non-Bitmap/Indexed modes, disabled at 16 and 32 bpc, and disabled on Smart
Objects (the Smart Filter path is #1860). It stays outside the adjustment
catalogue.

The command catalogue gains `image.adjustments.variations` after Equalize, its
enablement row uses a new 1/8-bit rule (`ADJUST_8`), and it is listed in the
modal command ids. `menu_adjust.cpp` wires the dialog with the shared
`ready()` (non-Smart-Object) and `adjustment_document_takes("variations")`
gates.

## Bridge

`cxxqt_object/image_variations` exposes free functions over `PictureView`:

- `image_variations_preview(view, values, x, y, w, h)` — apply the 13-double
  value vector to the visible section through the shared adjustment preview
  machinery, re-applied from the pre-preview baseline; no history.
- `image_variations_apply(view, values)` — apply the whole active layer inside
  the selection as one `"Variations"` state.
- `image_variations_thumbnail(view, values, size, show_clipping)` — render the
  current picture at a preview level, apply an incremental value vector, and
  return a `QImage`; with Show Clipping it marks newly clipped pixels in the
  approximation's warning colours (red for a channel reaching 255, blue for 0).

The value vector is ordered `[shadows r,g,b,lightness, midtones r,g,b,
lightness, highlights r,g,b,lightness, saturation]`. Malformed vectors fail
without touching pixels. The bridge checks
`adjustment_permitted(..., "variations", false)` before preview or commit.

## Dialog

`VariationsDialog` is modal and built like `MatchColorDialog`: the Original
thumbnail is captured before preview; Current Pick and the eight clickable
thumbnails are refreshed from the bridge after each edit. In preview mode the
bridge applies only the one-click incremental step to the live picture; with
Preview unchecked it applies the full accumulated state to the original
picture. Show Clipping is passed to the thumbnail bridge. Preview on/off,
Cancel, and the destructor cancel the live preview; OK commits one
`"Variations"` state and closes only on success. The tone/Saturation radio
group controls which band receives colour/lightness clicks and swaps the two
lower thumbnail labels in Saturation mode; the six colour buttons are disabled
in Saturation mode.

## Docs

`docs/04-image-ops/adjustments/variations.md` (`ADJ-034`) records the CS6
behaviour, the approximation above, the availability matrix, edge cases, and
parity criteria. The overview table adds Variations as a command-only
adjustment, the smart-filter note records that the destructive command now
exists while #1860 remains, and `PARITY.md` / `ROADMAP.md` move P-IMG-24 to
Complete while leaving #1860 open.
