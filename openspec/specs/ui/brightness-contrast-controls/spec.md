# ui/brightness-contrast-controls Specification

## Purpose
The Brightness/Contrast editor controls in the Image > Adjustments dialog and the Properties panel, including Use Legacy and the ranges it switches.

## Requirements

### Requirement: Use Legacy in the editor page

The Brightness/Contrast editor page SHALL show Brightness, Contrast, and a Use
Legacy check. The sliders SHALL range −150…150 and −50…100 with Use Legacy off,
and −100…100 each with it on. Toggling Use Legacy SHALL switch the layer between
its normal and legacy forms and clamp both values into the new ranges.

#### Scenario: The page carries Use Legacy and the mode's ranges [bcui_page]

- **WHEN** `pictura-render::brightness_contrast_page_has_use_legacy` builds the
  page for a normal block and for a legacy block
- **THEN** both pages list brightness, contrast, and useLegacy, and the slider
  ranges match the mode

#### Scenario: Toggling Use Legacy switches form and clamps [bcui_toggle]

- **WHEN** `pictura-render::use_legacy_toggle_switches_form_and_clamps` sets
  useLegacy on a normal 150/−50 block, and then off again
- **THEN** the first edit gives a legacy `brit` block of 100/−50, and the second
  gives a normal `CgEd` block of 100/−50

### Requirement: Use Legacy in the Image > Adjustments dialog

The Brightness/Contrast dialog SHALL show a Use Legacy check under the sliders,
level with Preview, as Photoshop does. Toggling it SHALL update the preview and
the slider ranges. Brightness and Contrast labels SHALL start at the same left
edge.

#### Scenario: The dialog toggles legacy and previews it [bcui_dialog_legacy]

- **WHEN** `tst_image_adjustments::brightnessContrastUseLegacyToggles` opens
  the dialog on a grey image, sets Brightness 150, and then checks Use Legacy
- **THEN** Brightness is clamped to 100, both slider ranges become −100…100, the
  preview changes to the legacy result, and OK records one history state

#### Scenario: The labels are aligned [bcui_dialog_labels]

- **WHEN** `tst_image_adjustments::brightnessContrastLabelsAligned` opens the
  dialog
- **THEN** the Brightness and Contrast labels have the same left edge

### Requirement: Use Legacy in the Properties panel

The Properties panel SHALL show Use Legacy for a Brightness/Contrast layer, and
its sliders SHALL take the mode's ranges after a toggle without the page being
rebuilt.

#### Scenario: The panel toggles legacy [bcui_panel_legacy]

- **WHEN** `tst_properties_panel::brightnessContrastUseLegacyInProperties`
  adds a Brightness/Contrast layer, checks Use Legacy in the Properties panel,
  and then undoes
- **THEN** the brightness slider's range becomes −100…100, the layer decodes as
  legacy, and Undo brings back the normal layer
