# imaging/image-variations Specification

## Purpose
The 8-bit destructive Variations command: its availability, approximated
thumbnail-grid adjustment kernel, and dialog preview/apply behavior.

## Requirements

### Requirement: Variations command and availability

The system SHALL provide `Image > Adjustments > Variations…` as a
dialog-opening command for the active pixel layer or embedded Smart Object. It
SHALL be enabled only on 8-bpc documents in RGB, CMYK, Lab, or Grayscale modes
and SHALL be disabled at 16 and 32 bpc and in Bitmap and Indexed modes. On an
embedded Smart Object it SHALL apply as a Smart Filter
(`imaging/smart-filter-variations`); on a raster layer it SHALL remain
destructive. Variations SHALL remain dialog-only: it SHALL have no
adjustment-layer entry, no Adjustments-panel tile, no PSD adjustment-layer
encoding, and SHALL stay outside the adjustment catalogue.

#### Scenario: Menu entry follows the 8-bit rule [variations_menu_depth]

- **WHEN** `tst_variations::menuAndDepthAvailability` and
  `pictura-script::variations_requires_eight_bit` inspect the command at 8, 16,
  and 32 bpc
- **THEN** the menu entry is labelled `Variations…`, enabled at 8 bpc, and
  disabled at 16 and 32 bpc

#### Scenario: Eight-bit document modes are enabled [variations_modes]

- **WHEN** `tst_variations::enabledInEightBitModes` switches an 8-bpc document
  through RGB, CMYK, Lab, and Grayscale, then Bitmap and Indexed
- **THEN** Variations is enabled in the first four modes and disabled in Bitmap
  and Indexed

#### Scenario: No layer or Smart Object entry [variations_not_smart]

- **WHEN** `tst_variations::smartObjectEnabledAndNoLayerEntry` selects an
  embedded Smart Object and opens the Layer and Adjustments menus
- **THEN** Variations is enabled on the 8-bpc Smart Object and appears in no
  adjustment-layer or Adjustments-panel entry

### Requirement: Variations approximation kernel

`pictura_adjust::apply` SHALL support
`Adjustment::Variations(VariationsParams)` with three tonal bands
(`shadows`, `midtones`, `highlights`) and a global `saturation`. Each band SHALL
hold an RGB colour shift and a lightness shift, and `saturation` SHALL be a
signed percentage; every value SHALL span `-100..=100` and be finite. For each
pixel, the kernel SHALL compute Rec.601 luma and the shared overlapping band
weights, add each band's weighted colour and equal-channel lightness shifts
scaled by `255/100`, then scale chroma about luma by `1 + saturation/100`,
clamp to `0..=255`, and round. In `ColorBalanceMode::Grayscale` it SHALL ignore
colour shifts and apply only lightness. All-zero parameters SHALL be a
bit-exact identity; alpha SHALL be preserved; out-of-range or non-finite values
SHALL return `AdjustError::InvalidParams` without mutating the buffer; and
`apply_native` SHALL refuse the adjustment as `AdjustError::Unsupported`
without mutating the store. The kernel is an approximation of Adobe's closed
Variations operator.

#### Scenario: Identity and alpha are exact [variations_identity_alpha]

- **WHEN** `pictura-adjust::variations_identity_alpha_validation` applies an
  all-zero Variations to an RGBA buffer and applies a non-zero Variations to an
  RGBA buffer
- **THEN** the zero case is bit-exactly unchanged and the non-zero case keeps
  the alpha plane bit-identical

#### Scenario: Colour shifts and tonal bands [variations_color_bands]

- **WHEN** `pictura-adjust::variations_color_shifts_and_bands` applies More
  Red, More Cyan, More Yellow, and More Blue shifts to a neutral pixel, then
  applies a red shift to dark, mid, and light pixels
- **THEN** More Red raises R relative to G and B, More Cyan lowers R, More
  Yellow lowers B, More Blue raises B, and each tonal band affects its own
  luminance region more than the others

#### Scenario: Lightness, saturation, and grayscale [variations_lightness_saturation]

- **WHEN** `pictura-adjust::variations_lightness_saturation_and_grayscale`
  applies Lighter and Darker, saturation `-100` and positive saturation, and a
  colour shift in Grayscale mode
- **THEN** Lighter raises and Darker lowers all channels, saturation `-100`
  makes every pixel gray, positive saturation increases channel spread, and
  Grayscale ignores the colour shift while still applying lightness

#### Scenario: Invalid parameters and native refusal [variations_validation_native]

- **WHEN** `pictura-adjust::variations_validation_and_native_refusal` passes an
  out-of-range or non-finite value, and calls `apply_native` with Variations on
  a depth-16 store
- **THEN** the 8-bit call returns `InvalidParams` with the buffer unchanged and
  the native call returns `Unsupported` with the store unchanged

### Requirement: Variations dialog, preview, and destructive apply

The shell SHALL present a modal Variations dialog with Original and Current
Pick thumbnails, six clickable colour thumbnails (More Green, More Yellow, More
Cyan, More Red, More Blue, More Magenta), Lighter and Darker thumbnails, a
Shadows / Midtones / Highlights / Saturation selector, a Fine–Coarse slider
spanning `1..=10` with default `5`, a Show Clipping checkbox, a Preview
checkbox, and OK / Cancel. A colour click SHALL add one percent step scaled by
Fine–Coarse along that direction to the selected tonal band, or change
saturation when Saturation is selected; Lighter / Darker SHALL add or subtract
one step of the selected band's lightness, becoming Less Saturated / More
Saturated in Saturation mode. Preview SHALL update the canvas without adding
history; Cancel SHALL restore the pre-dialog pixels exactly and add no history;
OK SHALL commit the accumulated settings inside the active selection as exactly
one `"Variations"` history state, and undo SHALL restore the prior pixels; OK
with all-zero settings SHALL close without creating a history state. Thumbnails
SHALL be rendered from the pre-dialog picture with the accumulated settings plus
their one-step delta, independent of Preview and the visible preview rect.
Show Clipping SHALL mark pixels whose variation newly clips a channel.

#### Scenario: Preview and Cancel restore exactly [variations_dialog_preview_cancel]

- **WHEN** `tst_variations::previewAndCancelRestores` opens the dialog, clicks
  More Red, toggles Preview, and cancels
- **THEN** the canvas changes while Preview is on, turning Preview off restores
  the original pixels, and Cancel leaves the layer bit-identical with no new
  history state

#### Scenario: OK applies inside the selection as one state [variations_apply_selection_undo]

- **WHEN** `tst_variations::appliesWithinSelectionAsOneState` makes a
  selection, opens Variations, clicks More Red, and OKs
- **THEN** only selected pixels change, history gains exactly one `Variations`
  state, and undo restores the original pixels

#### Scenario: Fine–Coarse scales the click step [variations_fine_coarse]

- **WHEN** `tst_variations::fineCoarseScalesStep` clicks More Red with the
  Fine–Coarse slider at 1 and then at 10 on the same image
- **THEN** the coarse step changes the pixel more than the fine step

#### Scenario: Saturation mode changes saturation [variations_saturation_mode]

- **WHEN** `tst_variations::saturationModeChangesSaturation` selects
  Saturation and clicks Less Saturated and More Saturated
- **THEN** the lower thumbnails carry those labels, the colour thumbnails are
  disabled, and the pixel's channel spread decreases then increases

#### Scenario: Thumbnails refresh and Show Clipping marks clipping [variations_thumbnails_clipping]

- **WHEN** `tst_variations::thumbnailsUpdateAndShowClipping` clicks More Red
  and then enables Show Clipping on an image driven to clip
- **THEN** the Current Pick thumbnail changes, the Original thumbnail does not,
  and Show Clipping changes the thumbnail pixels
