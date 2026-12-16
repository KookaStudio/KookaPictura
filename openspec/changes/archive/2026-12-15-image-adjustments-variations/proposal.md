# Proposal: image-adjustments-variations

## Why

CS6 has **Image > Adjustments > Variations…**: a thumbnail-grid dialog
(Original / Current Pick, More Green / Yellow / Cyan / Red / Blue / Magenta,
Lighter / Darker, a Shadows / Midtones / Highlights / Saturation selector, a
Fine–Coarse slider, and Show Clipping). Pictura has no Variations command,
adjustment kernel, dialog, or docs page (#1859). The bit-depth contract already
names Variations as the adjustment unavailable at 16 bpc.

Variations as a Smart Filter is the follow-up (#1860), so this change ships the
destructive 8-bit command only.

## What Changes

- **`pictura-adjust`**: a new `variations` module and
  `Adjustment::Variations(VariationsParams)`. The approximation applies
  band-weighted RGB colour and lightness shifts to Shadows, Midtones, and
  Highlights plus a global saturation shift, using the existing overlapping
  tonal-band weights. It is marked as an approximation of Adobe's closed
  kernel. Native-depth apply refuses it as dialog-only.
- **`pictura-app` Rust bridge**: `image_variations` with preview, destructive
  apply, and a thumbnail renderer for the dialog. It is enabled only for
  8-bpc documents that are not Bitmap/Indexed and not Smart Objects.
- **`pictura-app` C++ shell**: a modal `VariationsDialog` with the CS6
  thumbnail grid, tone/Saturation selector, Fine–Coarse slider, Show Clipping,
  Preview, and OK / Cancel; the `Image > Adjustments > Variations…` command in
  the command catalogue and Image menu.
- **Docs and trackers**: a new `docs/04-image-ops/adjustments/variations.md`
  contract page, the overview availability row, the smart-filter note, and
  `PARITY.md` / `ROADMAP.md` status.

## Capabilities

### New Capabilities

- `imaging/image-variations`: the Variations command, its availability, the
  approximated adjustment kernel, and the thumbnail-grid dialog.

### Modified Capabilities

None. Variations is dialog-only and stays outside the adjustment catalogue,
like HDR Toning, Match Color, and Replace Color.

## Impact

`pictura-core` (`VariationsParams`, `Adjustment::Variations`), `pictura-adjust`
(`variations` kernel and tests), `pictura-render` (type re-export and CPU
dispatch), `pictura-script` (command entry and 8-bit enablement row),
`pictura-app` (`image_variations` bridge, `VariationsDialog`, menu wiring,
Qt Test), `docs/04-image-ops/adjustments/variations.md`, `docs/04-image-ops/
adjustments-overview.md`, `docs/05-layers/smart-filters.md`, `PARITY.md`, and
`ROADMAP.md`. No new dependency. Closes #1859.
