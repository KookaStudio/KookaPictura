# Design

## Context

The adjustment catalogue (`adjustment-facts-single-source`) gives each kind one
row, so a new kind is mostly a new row plus its maths, block codec and parameter
page. Pictura Raw's Basic stage (`pictura-adjust/src/pictura_raw/basic.rs`)
already implements Exposure, Contrast and the four tone bands, as `ponytail:`
approximations on `f32` planes.

## Decisions

### Control set and ranges

The six controls of the Camera Raw Basic Light group, with the ranges the
shipped Pictura Raw panel uses (`acr_basic_panel.cpp`): Exposure −5…+5 with
two decimals, and the other five −100…+100. `LightParams` stores them as `f64`
fields in that order. The dialog and new-layer defaults are both all-zero, so
the row declares one builder for both.

### One kernel, shared with Pictura Raw

New module `pictura-adjust/src/light.rs` holds
`light_pixel(&LightParams, [f32; 3]) -> [f32; 3]`. It runs the three stages
per pixel, in Pictura Raw's order and with Pictura Raw's intermediate `f32`
rounding. `basic.rs` now calls it for those stages instead of its own loops.
Every stage is per-pixel, so stage-by-stage over planes and pixel-by-pixel give
the same values. The existing Pictura Raw tests, unchanged, prove the outputs
stay byte-identical. That is the invariant, so the kernel keeps `f32` rather
than moving to `f64`.

- 8-bit `apply`: one `Adjustment::Light` arm that maps each pixel through the
  kernel and rounds to `u8`.
- Native depth: one arm in `native.rs` calling the shared `map` with the
  kernel, with `f64` ↔ `f32` at the edges. `native.rs` is at 1144 of its 1200
  lines, so the logic lives in `light.rs`, and the arm stays three lines.
- 32-bit follows `map`'s existing normalized-range convention, like Vibrance.

Validation (finite values, ranges) lives in `light.rs` and is used by both
paths.

### Catalogue and kind

`AdjustmentKind::Light` (`"light"`) follows `ShadowsHighlights` in the
generated declaration, and its row follows the Shadows/Highlights row. The
Image > Adjustments order comes from row order, and CS6 puts
Shadows/Highlights directly after Selective Color, so Light goes after both.
Every CS6 group keeps its order, and Light lands in the section that ends with
HDR Toning. Its row is `dialog(Light, "Light", "adjustments.light", "Light",
light_dialog, Some(light_dialog), GpuRoute::None)`. Because the row is a
`dialog` row, it supplies the Image > Adjustments entry, the layer entry, the
tile and the menu row. The tests that pin counts (`ALL.len() == 25`, sixteen
dialogs or layers, nineteen panel entries) move to the new counts in the same
commit.

### PSD block `PkLt`

The layout follows `expA`: a `u16` version (1), then six big-endian `f32`
values in control order, 26 bytes. `decode_light` rejects another version, a
short payload, a non-finite value or an out-of-range value. The block is then
undecodable, kept verbatim by the existing raw-key path, and composites as no
adjustment. `PkLt` joins `ADJUSTMENT_KEYS` so the reader classifies the layer as
an adjustment layer. The `Pk` prefix follows the project-owned curves footer
`PkCv`. The key is marked `ponytail:` as project-owned: Adobe's own key for this
layer is unknown without a CC-saved oracle file.

### Properties page

In `adjustment_params.rs`, `Adjustment::Light` gets a `plain("Light", …)` page
with six `F32(offset)` sliders at offsets 2, 6, 10, 14, 18 and 22. Exposure has
two decimals and the rest none. The generic editor writes the block in place,
so undo and recording come from the existing path.

### Icon

`assets/icons/adjustments.light.svg` is a copy of the vendored
`theme.sun.svg`, mapped as `{"kind": "the previous outline set", "slug": "sun", "match":
"good"}` and listed in `assets/pictura.qrc`. Nothing new needs provenance.

## Risks

- **Count churn.** Several Rust and Qt tests pin the kind counts. They are
  updated, never loosened, and each new count is asserted exactly.
- **Command catalogue golden.** `pictura-script/tests/golden/catalogue.tsv`
  gains the two Light commands. That is a golden change and is called out in
  the PR.
- **Pictura Raw byte identity.** If sharing the kernel changes any Pictura Raw
  output, the refactor is wrong. The Pictura Raw tests are not edited to make
  it pass.
