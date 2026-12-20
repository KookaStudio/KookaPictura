# imaging/light-adjustment Specification

## Purpose
The CC Light adjustment (#1517): the Camera Raw Basic panel's Light controls as
an editable adjustment layer and an Image > Adjustments dialog, rendered by the
tone kernel Pictura Raw shares, and saved in a project-owned PSD block.

## Requirements

### Requirement: Light adjustment controls

The Light adjustment SHALL carry the six controls of the Camera Raw Basic
panel's Light group, in this order and with these ranges, all defaulting to 0:

- Exposure, in stops, `-5.00..=5.00`, shown with two decimals;
- Contrast, `-100..=100`;
- Highlights, `-100..=100`;
- Shadows, `-100..=100`;
- Whites, `-100..=100`;
- Blacks, `-100..=100`.

`apply` SHALL refuse a non-finite value or a value outside its range with
`AdjustError::InvalidParams`, and SHALL leave the buffer unchanged when it
refuses.

#### Scenario: Out-of-range Light values are refused [light_params_ranges]

- **WHEN** Light is applied with Exposure `5.5`, with Exposure `NaN`, or with
  Contrast, Highlights, Shadows, Whites or Blacks at `101` or `-101`
- **THEN** `apply` returns `AdjustError::InvalidParams` and the buffer is
  unchanged

#### Scenario: Neutral Light is the exact identity [light_neutral_identity]

- **WHEN** Light is applied with all six controls at 0 to any 8-, 16- or 32-bit
  buffer
- **THEN** the output equals the input byte for byte

### Requirement: Light renders with the Pictura Raw tone stages

Light SHALL apply, per pixel and in this order, the Exposure, Contrast, and
Highlights/Shadows/Whites/Blacks stages of the Pictura Raw Basic tab, through one
kernel shared with Pictura Raw. Exposure SHALL be a linear-light gain of
`2^exposure`. Contrast SHALL be a monotone curve about mid-grey. Highlights,
Shadows, Whites and Blacks SHALL be luminance-weighted band offsets. Light SHALL
preserve alpha and the channel count. Adobe's Light curves are closed, so these
stages SHALL be marked as approximations, and no test SHALL claim Adobe parity.

Sharing the kernel SHALL NOT change Pictura Raw output: Pictura Raw renders
SHALL stay byte-identical to the renders before the kernel was shared.

#### Scenario: Light matches the Pictura Raw Basic stages [light_matches_pictura_raw]

- **WHEN** an 8-bit RGB buffer is adjusted by Light with a given set of the six
  values, and separately rendered by Pictura Raw with the same six Basic values
  and every other Pictura Raw control unset
- **THEN** the two results are identical

#### Scenario: Each control moves tone in its direction [light_controls_direction]

- **WHEN** a 256-step grey ramp is adjusted by each control alone at `+50` (or
  Exposure `+1`) and at `-50` (or Exposure `-1`)
- **THEN** Exposure, Highlights, Shadows, Whites and Blacks raise the ramp's mean
  at the positive value and lower it at the negative value, and Contrast widens
  the spread between the quarter-tone and three-quarter-tone samples at the
  positive value and narrows it at the negative value

#### Scenario: Light keeps alpha [light_alpha_preserved]

- **WHEN** Light with non-zero controls is applied to an RGBA buffer with varied
  alpha
- **THEN** every alpha sample is unchanged

### Requirement: Light at native depth

Light SHALL apply at the document's native depth for 8-, 16- and 32-bit RGB
documents through the shared native-depth colour-plane map, without converting
the document to 8 bits. 32-bit samples SHALL use the same normalized range and
clamping as the other native-depth colour adjustments.

#### Scenario: Light agrees across depths [light_native_depth]

- **WHEN** the same non-neutral Light is applied to an 8-bit buffer and to its
  16-bit and 32-bit widenings
- **THEN** the 16-bit and 32-bit results, reduced to 8 bits, are within 1 of the
  8-bit result in every sample

### Requirement: Light layers persist in a project-owned PSD block

A Light layer SHALL be written to PSD and PSB under the
project-owned additional-layer-info key `PkLt`: a big-endian `u16` version of 1,
then six big-endian `f32` values in the control order. Reading SHALL restore an
equal Light layer that stays editable. A `PkLt` block with another version or the
wrong length SHALL be preserved verbatim, as other undecodable adjustments are,
and SHALL composite as no adjustment. Photoshop does not know this key, so the
format SHALL be marked as project-owned, and Photoshop SHALL NOT be claimed to
read the layer; the file's composite image still shows the adjustment.

#### Scenario: Light round-trips through PSD [light_psd_round_trip]

- **WHEN** a document with a Light layer holding non-zero values in every control
  is written to PSD and read back
- **THEN** the layer's block is under `PkLt` and decodes to the same six values

#### Scenario: A reopened Light layer stays editable [light_psd_reopen_editable]

- **WHEN** a document with an edited Light layer is saved, closed and reopened in
  the application
- **THEN** the layer is still a Light adjustment layer, the Properties panel shows
  the saved values, and the canvas matches the composite before saving

#### Scenario: A malformed Light block is kept and ignored [light_psd_malformed]

- **WHEN** a PSD holds a `PkLt` block with version 2 or a truncated payload, and is
  read, composited and written
- **THEN** compositing applies no adjustment for that layer, and the block's bytes
  are written back unchanged

### Requirement: Light panel icon

The Adjustments panel's Light tile SHALL use the bundled
`adjustments.light` lightbulb. It SHALL be distinct from the theme's sun
glyph and recorded in the icon provenance map.

#### Scenario: The Light icon resolves [light_icon_resolves]

- **WHEN** the Light tile and the theme sun icon are requested
- **THEN** both render, and their glyphs differ

### Requirement: Light adjustment layer and its GPU route

Light SHALL be a non-destructive adjustment layer created from Layer > New
Adjustment Layer > Light…, the Layers panel New Fill / Adjustment menu, the
Adjustments panel tile and the Adjustments panel menu. A new layer SHALL be named
`Light` like the other adjustment layers and carry the all-zero default. The
Properties panel SHALL edit its six controls with the ranges above, and each
edit SHALL be undoable. Image > Adjustments > Light… SHALL open a dialog on the
same six controls at their defaults and apply the result destructively. Light
SHALL route inline on the GPU compositor: in a GPU-eligible document a Light
layer SHALL composite on the GPU and match the CPU result within ±1 LSB. A
document the GPU declines for its depth SHALL composite its Light layer on the
CPU.

#### Scenario: Creating a Light layer [light_layer_create]

- **WHEN** Layer > New Adjustment Layer > Light… is chosen with a document open
- **THEN** a layer named `Light` with a Light block at the default is added above
  the active layer and selected, its controls appear in the Properties panel, and
  Undo removes it

#### Scenario: A Light layer composites like a direct apply [light_layer_composite]

- **WHEN** a Light layer with Exposure `+1` and Shadows `+40` sits over an 8-bit
  pixel layer and the document is composited
- **THEN** the composite equals the pixel layer adjusted directly with the same
  Light values, and masking the Light layer to black leaves the pixel layer
  unchanged

#### Scenario: Properties edits the six controls [light_properties_edit]

- **WHEN** a Light layer is selected and its Exposure and Blacks are changed in the
  Properties panel
- **THEN** the panel shows six controls with the documented ranges, the layer's
  block carries the new values, the canvas updates, and Undo restores the prior
  values

#### Scenario: Image > Adjustments > Light applies destructively [light_image_dialog]

- **WHEN** Image > Adjustments > Light… is opened on a pixel layer, Highlights is
  set to `-60`, and the dialog is accepted
- **THEN** the dialog opened with all six controls at 0, and the pixel layer's
  pixels now equal a direct apply of that Light

#### Scenario: The GPU compositor plans a Light layer inline [light_gpu_inline]

- **WHEN** the GPU compositor plans an 8-bit document holding a non-neutral Light
  layer
- **THEN** it accepts the document and plans the layer as inline kind 8 carrying
  Exposure, Contrast / 100 and the four bands / 100

#### Scenario: A high-bit Light document composites on the CPU [light_gpu_high_bit]

- **WHEN** the GPU eligibility check runs on a 16-bit document holding a Light
  layer
- **THEN** it returns `Err(GpuError::UnsupportedDepth)`

### Requirement: Light tone band weights preserve endpoints

The shared Light tone kernel SHALL weight Shadows by a bell that vanishes at
black and mid-grey, Highlights by a smooth upper-range weight, Whites by a
smooth white-end gain, and Blacks by a bottom-range offset, so a positive
Shadows setting does not lift pure black into a washed output. The CPU and WGSL
routes SHALL keep the same formula.

#### Scenario: Shadow and highlight bands keep black black [light_tone_bands_preserve_black]

- **WHEN** a grey ramp including pure black and near-white is rendered with Highlights -33, Shadows 28, Whites 0 and Blacks -19
- **THEN** pure black remains zero, a lower midtone rises, and an upper tone falls
