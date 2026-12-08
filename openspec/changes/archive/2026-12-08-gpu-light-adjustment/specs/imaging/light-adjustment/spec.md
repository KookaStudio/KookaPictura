## REMOVED Requirements

### Requirement: Light adjustment layer

Light SHALL be a non-destructive adjustment layer created from Layer > New
Adjustment Layer > Light…, the Layers panel New Fill / Adjustment menu, the
Adjustments panel tile and the Adjustments panel menu. A new layer SHALL be named
`Light` like the other adjustment layers and carry the all-zero default. The
Properties panel SHALL edit its six controls with the ranges above, and each
edit SHALL be undoable. Image > Adjustments > Light… SHALL open a dialog on the
same six controls at their defaults and apply the result destructively. Light
SHALL have no GPU route: a Light layer SHALL composite on the CPU, and the GPU
compositor SHALL decline it.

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

#### Scenario: The GPU compositor declines a Light layer [light_gpu_falls_back]

- **WHEN** the GPU compositor plans a document holding a non-neutral Light layer
- **THEN** it declines that layer, and the composite is the CPU result

**Reason**: Light gains a GPU route (#1724); the CPU-only sentence and the decline scenario no longer hold.
**Migration**: Replaced by "Light adjustment layer and its GPU route" below, which keeps the other scenarios unchanged.

## ADDED Requirements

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
