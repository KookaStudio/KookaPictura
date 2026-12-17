# Proposal: brightness-contrast-parity

## Why

#1871: Brightness/Contrast does not match Photoshop. At Brightness 150 /
Contrast 100 Photoshop blows the highlights out, and Pictura barely changes the
image. The dialog has no Use Legacy check, and its Contrast label is indented
while Photoshop aligns the two labels. Both curves were guesses taken from the
spec's open questions. The owner has since run a probe ramp through Photoshop
at 26 settings and saved a PSD with a normal layer and a legacy layer.

The PSD also shows how the mode is stored. A normal layer writes zeros to `brit`
and keeps its values in a `CgEd` descriptor (`Brgh`, `Cntr`, `means`, `Lab `,
`useLegacy`, `Auto`). A legacy layer writes its values to `brit` and has no
`CgEd`. Pictura read `brit` only, so a Photoshop normal layer opened as a no-op,
and every layer Pictura saved opened in Photoshop as legacy.

## What Changes

- The legacy curve is the one Photoshop uses, which is exact on every probe:
  add Brightness, then stretch about a pivot by `(100+c)/100` (c < 0) or
  `100/(100−c)` (c > 0). Contrast 100 is a threshold at the pivot. The dialog
  pivots at the adjusted pixels' mean luma, an adjustment layer at 127. Both
  ranges are −100…100.
- The normal curve is fitted to the probes (approximate; Adobe's algorithm is
  closed). Brightness is a line of slope `2^(b/110)` from black into a smooth
  tail that reaches white. Lowering is the inverse of raising. Contrast is
  `y − 0.00098·c·sin(2πy)`, applied after brightness. It is within 1 level on
  most probes and within 3 levels on all.
- 8-bit and native 16-bit run the same curve. The GPU applies it through the
  lookup-table route, so CPU and GPU match by construction.
- PSD: `CgEd` is read and written. A normal layer saves a zeroed `brit` plus
  `CgEd`. A legacy layer saves `brit` alone. A `brit`-only layer opens as
  legacy, as it does in Photoshop.
- UI: the Image > Adjustments dialog and the Properties panel show Use Legacy.
  Toggling it switches the slider ranges. The dialog's labels are aligned.

## Capabilities

### New Capabilities

- `imaging/brightness-contrast-curves`: the normal and legacy curves, their
  ranges, the depth paths, and the GPU route.
- `codec/psd-brightness-contrast`: reading and writing `brit` and `CgEd`.
- `ui/brightness-contrast-controls`: Use Legacy in the dialog and the
  Properties panel, the range switch, and the label alignment.

### Modified Capabilities

- `imaging/adjustment-ui`: the Brightness/Contrast encoder writes the `CgEd`
  form, and a legacy encoder writes `brit`.

## Impact

`pictura-adjust` (`tonal`, `native`, `apply`), `pictura-codec` (`layer_content`,
`read/record`, `write_layers`, `normalize_content`), `pictura-core`
(`layer_content` key lists), `pictura-render` (`adjustment_params`, catalogue
GPU route, shader), `pictura-app` (`slider_dialog`, `adjustment_controls`),
`PARITY.md`. Brightness/Contrast layers saved by earlier Pictura builds open as
legacy, which matches Photoshop (owner decision). Closes #1871.
