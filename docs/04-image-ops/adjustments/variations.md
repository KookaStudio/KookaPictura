# Variations

- **Spec ID:** `ADJ-034`
- **Status:** `Draft`
- **Parity tier:** `Core`
- **New in CS6:** `No` — the Variations command and its thumbnail-grid dialog
  date to earlier Photoshop releases; CS6 can also apply it as a Smart Filter.
- **Depends on:** `ADJ-000` adjustments-overview, `04-image-ops/image-modes.md`
  (`IMG-004`), `04-image-ops/bit-depth-and-conversion.md` (`IMG-005`),
  `01-architecture/document-model.md` (`ARCH-008`),
  `01-architecture/undo-history.md` (`ARCH-009`),
  `05-layers/smart-filters.md`.

> All module and widget names below are **design proposals** unless they name
> the shipped implementation. The repository contains a working approximation;
> this file is the behavioural contract for the feature. Facts not confirmed by
> a fetched CS6 source are marked *(inferred)*.

## CS6 behavior

**Variations** is a destructive `Image > Adjustments` dialog that previews a
grid of one-step colour and tonal variations around the current pick, so the
user can click toward a correction and watch the result build up.

- **Menu.** `Image > Adjustments > Variations…`. It is dialog-only: CS6 offers
  no Variations adjustment layer and no Adjustments-panel tile. On a Smart
  Object it applies as a Smart Filter; on a raster layer it is destructive.
- **Thumbnail grid.** Two reference thumbnails, **Original** and **Current
  Pick**, sit beside six clickable colour variations: **More Green**, **More
  Yellow**, **More Cyan**, **More Red**, **More Blue**, and **More Magenta**.
  Below the pick are **Lighter** and **Darker** (in Saturation mode they become
  **Less Saturated** and **More Saturated** *(inferred labels)*).
- **Tone range selector.** **Shadows**, **Midtones**, **Highlights**, and
  **Saturation** choose what the next click modifies. Shadows / Midtones /
  Highlights restrict a colour or lightness click to that luminance region;
  Saturation switches the clicks to a global saturation change.
- **Fine–Coarse.** A slider changes how much one thumbnail click moves the
  current pick. Fine makes small steps, Coarse makes large steps.
- **Show Clipping.** When checked, clipped areas are highlighted in the
  thumbnails (a warning colour for clipped highlights and shadows).
- **Preview.** A Preview checkbox updates the canvas while the dialog is open;
  Cancel restores the layer exactly, and OK applies the accumulated result as
  one history state.
- **Bit depth.** CS6's 16-bit availability note says every colour/tonal
  adjustment works at 16 bpc **except Variations**; Variations is therefore
  unavailable at 16 and 32 bpc and works only at 8 bpc.

## UI surface

| Location | Type | Shortcut | Notes |
|---|---|---|---|
| `Image > Adjustments > Variations…` | Menu command + modal dialog | — | Destructive; no adjustment-layer or panel entry. |
| Dialog > Original / Current Pick | Thumbnails | — | Original is the pre-dialog picture; Current Pick reflects the accumulated settings. |
| Dialog > More Green / Yellow / Cyan / Red / Blue / Magenta | Clickable thumbnails | — | Each click adds one Fine–Coarse step in the selected band. |
| Dialog > Lighter / Darker | Clickable thumbnails | — | Lightness steps; Less / More Saturated in Saturation mode. |
| Dialog > Shadows / Midtones / Highlights / Saturation | Radio group | — | Target of the next click. |
| Dialog > Fine / Coarse | Slider (`1..=10`, default `5`) | — | Per-click step size. |
| Dialog > Show Clipping | Checkbox | — | Highlights clipped pixels in the thumbnails. |
| Dialog > Preview | Checkbox | — | Live canvas preview. |
| Dialog > OK / Cancel | Buttons | — | OK commits one `Variations` state; Cancel restores exactly. |

## Parameters & ranges

| Control | Type | Default | Range / options | Notes |
|---|---|---|---|---|
| Active tone range | enum | Midtones *(inferred)* | Shadows / Midtones / Highlights / Saturation | Chooses the band a click modifies. |
| Fine–Coarse | int | 5 | 1–10 | Per-click step in percent. |
| Shadows / Midtones / Highlights colour | RGB percent | 0,0,0 | each component −100…+100 | Accumulated colour shift for the band. |
| Shadows / Midtones / Highlights lightness | percent | 0 | −100…+100 | Accumulated equal-channel lightness shift. |
| Saturation | percent | 0 | −100…+100 | Global chroma scale about luma. |
| Show Clipping | bool | off | on / off | Warning overlay in thumbnails. |
| Preview | bool | on | on / off | Live canvas update. |

The CS6 Help does not publish numeric ranges or defaults for the Fine–Coarse
slider, the default tone range, or the click step; the values above are the
shipped approximation's contract.

## Algorithms & pipeline

Adobe's Variations kernel is closed. This page pins a deterministic
behavioural approximation (`pictura_adjust::variations`); no parity with CS6
output is claimed.

### Tonal bands and colour shifts

Each pixel is reduced to Rec.601 luma `Y = 0.299R + 0.587G + 0.114B` and the
shared overlapping band weights

```
w_shadows    = (1 − Y)²
w_highlights = Y²
w_midtones   = 1 − w_shadows − w_highlights
```

(the same parabola windows as Color Balance). For each channel `c`, the kernel
adds

```
Δc = ( Σ_b w_b · (color_b[c] + lightness_b) ) · 255 / 100
```

where `b` runs over shadows, midtones, and highlights. Colour shifts and
lightness are stored in percent so the dialog can accumulate clicks in a
bounded range. In a Grayscale document the colour components are ignored and
only `lightness_b` is applied, so no cast is introduced.

### Saturation

After the band shifts, saturation scales each channel's chroma about the
output luma `Y'`:

```
c' = Y' + (c − Y') · (1 + saturation / 100)
```

so `saturation = −100` yields neutral gray, a neutral pixel is unchanged, and
positive values increase channel spread. The result is clamped to `0..=255`
and rounded; alpha is untouched. All-zero parameters are an exact identity.

### Dialog click model

The six colour directions are complementary channel vectors:

| Thumbnail | RGB delta per step |
|---|---|
| More Green | `[0, +1, 0]` |
| More Yellow | `[0, 0, −1]` |
| More Cyan | `[−1, 0, 0]` |
| More Red | `[+1, 0, 0]` |
| More Blue | `[0, 0, +1]` |
| More Magenta | `[0, −1, 0]` |

One click adds `Fine–Coarse` percent along the vector to the selected band, or
adds ±`Fine–Coarse` to saturation in Saturation mode. Lighter / Darker add
±`Fine–Coarse` to the selected band's lightness (or Less / More Saturated
change saturation). Accumulated values clamp to `−100…+100`. Every
thumbnail applies the full accumulated state plus its one-step delta to the
pre-dialog picture, so Preview on/off and a partial visible preview rect cannot
make a thumbnail disagree with what a click commits.

### Show Clipping

The shipped thumbnail renderer is an approximation: when Show Clipping is on,
any thumbnail pixel whose variation newly clips a channel is marked red when a
channel reaches 255 from below, or blue when a channel reaches 0 from above.
CS6's exact warning colours and clipping test are not published.

## Rust module mapping

- `pictura-core::VariationsBand` / `VariationsParams` — the three tonal bands
  and global saturation, in percent, and the Smart Filter step slots
  (`to_slots` / `from_slots`).
- `pictura-adjust::variations` — validation, the band/lightness/saturation
  kernel, Grayscale handling, and `Adjustment::Variations`. Dialog-only, so
  `apply_native` refuses it.
- `pictura-app::image_variations` bridge — preview, destructive apply, Smart
  Filter routing, and thumbnail rendering over a `PictureView`; the 13-double
  value vector is `[shadows r,g,b,lightness, midtones …, highlights …,
  saturation]`.
- No PSD adjustment-layer encoding; on a Smart Object it is stored in the
  Pictura-only generic PTFL record with a `variations` adjustment step.

## Qt6 component mapping

| Proposal | Base | Responsibility |
|---|---|---|
| `VariationsDialog` | `QDialog` | Thumbnail grid, tone/Saturation radio group, Fine–Coarse slider, Show Clipping, Preview, OK / Cancel. |
| `Image > Adjustments > Variations…` | Menu command | Opens the dialog over the active pixel layer or embedded 8-bpc Smart Object; disabled at 16/32 bpc and Bitmap/Indexed. |

## Data-model impact

- **No adjustment layer / no PSD adjustment key.** Destructive on a raster
  layer; a Smart Filter on an embedded Smart Object.
- **Undo.** OK commits one `"Variations"` history state of tile deltas (or one
  Smart Filter entry); Cancel and the dialog destructor cancel the live preview
  and restore the pre-dialog pixels.
- **Selection.** The destructive apply is confined to the active selection by
  the shared adjustment pipeline, like the other Image > Adjustments commands;
  on a Smart Object a selection becomes the filter mask.
- **Smart Filter.** On an embedded 8-bpc Smart Object, OK appends one
  "Variations" Smart Filter stored in the Pictura-only generic PTFL record with
  a `variations` adjustment step. Double-clicking the row reopens the dialog
  prefilled and OK replaces the entry in place.

## Edge cases

- **8 / 16 / 32 bpc** — only 8 bpc is enabled; 16 and 32 bpc grey the command
  and the bridge refuses preview/apply.
- **Bitmap / Indexed** — unavailable.
- **Grayscale** — colour shifts are ignored; lightness still applies and
  saturation is a no-op.
- **CMYK / Lab** — the kernel operates on the working RGB raster through the
  shared adjustment pipeline; no extra mode-specific conversion is added.
- **Selection** — preview and commit follow the active selection; outside
  pixels stay unchanged.
- **Identity** — zero parameters are a no-op; a fresh dialog with no clicks
  changes nothing, and OK with all-zero settings creates no history state.
- **Clipping** — large Fine–Coarse steps clamp channels at 0 and 255; Show
  Clipping marks those pixels in the thumbnails.
- **1-px / empty / huge documents** — the kernel is pointwise and tile-safe;
  thumbnails render from a reduced preview level.
- **Smart Object** — enabled on an embedded 8-bpc Smart Object as a Smart
  Filter; linked and legacy placed Smart Objects refuse it.

## Parity acceptance criteria

1. Given an 8-bpc RGB document, `Image > Adjustments > Variations…` is enabled,
   opens the thumbnail-grid dialog, and is disabled at 16 and 32 bpc.
2. Given an 8-bpc document in CMYK, Lab, or Grayscale, the command is enabled;
   in Bitmap or Indexed it is disabled.
3. Given a neutral mid-grey pixel, one More Red click raises red relative to
   green and blue; More Cyan lowers red, More Yellow lowers blue, and More Blue
   raises blue.
4. Given a shadows / midtones / highlights selection, the same colour click
   affects the matching luminance region more than the other two.
5. Given a colour pixel, saturation −100 yields neutral grey and positive
   saturation increases channel spread; Lighter raises and Darker lowers all
   channels.
6. Given a Grayscale document, a colour click leaves the pixels unchanged and
   Lighter still brightens them.
7. Given a live preview, Cancel restores the layer bit-exactly with no history
   state; OK commits exactly one `"Variations"` state inside the selection and
   undo restores the prior pixels.
8. Given the dialog open, Original stays unchanged while Current Pick and the
   neighbour thumbnails refresh; Show Clipping marks clipped thumbnail pixels.
9. Given a Smart Object, no adjustment-layer or Adjustments-panel entry
   exists; at 16/32 bpc the command is disabled.
10. Given an embedded 8-bpc Smart Object, Variations is enabled, Cancel
    restores the chain, OK appends one "Variations" Smart Filter with a
    selection as mask, and double-clicking the row reopens the dialog prefilled
    and replaces the entry in place.

## Sources

- CS6 Help reference (`https://help.adobe.com/archive/en/photoshop/cs6/photoshop_reference.pdf`):
  Variations dialog thumbnail grid, tone/Saturation selector, Fine–Coarse and
  Show Clipping controls, destructive command behavior, and the 16-bit
  availability note ("every adjustment except Variations").
- `docs/04-image-ops/bit-depth-and-conversion.md` and
  `docs/05-layers/smart-filters.md`: the existing Pictura availability and
  Smart Filter notes.
- The approximation model and click directions are project-owned; no Adobe
  algorithm or source was used.

## Open questions

- **Exact Adobe kernel.** The colour/lightness/saturation math, band falloffs,
  and Fine–Coarse step curve are closed; this implementation's approximation
  is not calibrated against CS6 output. *Resolves with:* CS6 sample-pixel
  calibration.
- **Exact CS6 defaults and ranges.** The default tone range, Fine–Coarse
  numeric range, saturation thumbnail labels, and Show Clipping colours are
  *(inferred)*. *Resolves with:* a CS6 dialog capture.
- **Presets.** Whether CS6's Load/Save Preset buttons belong in this dialog
  was not part of #1859; they are not implemented here.
