# ui/hue-saturation-controls Specification

## Purpose
Define the Hue/Saturation dialog and Properties panel controls for Colorize, range-band editing, eyedropper sampling, the on-image tool, and Colorize-capable built-in presets.

## Requirements

### Requirement: Dialog Colorize controls

The Hue/Saturation dialog SHALL enable the Colorize checkbox and switch the
Hue/Saturation/Lightness controls to absolute Colorize editing while checked.
Enabling Colorize SHALL seed the colorize hue from the current foreground colour
and use 0 degrees when the foreground is black or white. Colorize edits SHALL
preview, cancel, and apply through the dialog transaction.

#### Scenario: Colorize previews and applies [hue_colorize_dialog]

- **WHEN** Colorize is checked, the colorize saturation is raised, and the
  dialog is accepted or cancelled
- **THEN** the preview shows the colorized pixels, Cancel restores them, and OK
  records one Hue/Saturation state

#### Scenario: Colorize hue follows the foreground [hue_colorize_foreground]

- **WHEN** Colorize is enabled with a chromatic foreground colour and again
  with black or white foreground
- **THEN** the colorize hue matches the chromatic foreground hue in the first
  case and is 0 degrees in the second

### Requirement: Properties panel Colorize

The Properties panel SHALL expose a Colorize checkbox for a Hue/Saturation
adjustment layer. Checking it SHALL switch the panel to the absolute Colorize
controls, and Reset SHALL restore the neutral non-colorizing adjustment.

#### Scenario: Panel toggles Colorize and resets [hue_colorize_panel]

- **WHEN** Colorize is checked in the Properties panel, edited, committed, and
  then reset
- **THEN** the panel shows the Colorize controls and values, the canvas changes
  under the adjustment layer, and Reset restores Colorize off with neutral
  values

### Requirement: Range-band editing

The Hue/Saturation dialog SHALL show a colour-range bar with four handles for
the selected colour range. Dragging an outer triangle SHALL change fall-off
without changing the range width; dragging the fall-off region or inner handle
SHALL change the range while preserving fall-off; dragging the centre SHALL
move the whole band; and Ctrl/Cmd-dragging SHALL re-centre the band on the
pointer. Moving a range into another colour family SHALL update its name and
number duplicates within that family.

#### Scenario: Range bar edits band geometry [hue_band_bar]

- **WHEN** a range is selected and each handle class is dragged on the range
  bar
- **THEN** the stored band degrees and the preview update according to the drag
  semantics

#### Scenario: Moving a range renames it [hue_band_names]

- **WHEN** the Yellows range is moved into the red colour region
- **THEN** the range menu names it Reds 2 while Reds keeps its name

### Requirement: Eyedropper sampling

The Hue/Saturation dialog SHALL provide Eyedropper, Add To Sample, and
Subtract From Sample tools that sample the opening canvas colour. Eyedropper
SHALL recenter the selected range on the sampled hue, Add SHALL expand the
band to include the sampled hue, and Subtract SHALL shrink the band to exclude
it. While an eyedropper is active, Shift SHALL add and Alt/Option SHALL
subtract.

#### Scenario: Eyedroppers set add and subtract [hue_eyedroppers]

- **WHEN** the three eyedropper modes sample a chromatic pixel, including with
  Shift and Alt modifiers
- **THEN** the selected range band recenters, expands, or shrinks accordingly

### Requirement: On-image adjustment tool

The Hue/Saturation dialog SHALL provide an on-image tool that selects the
colour range containing the clicked pixel. A plain horizontal drag SHALL change
that range's saturation; a Ctrl/Cmd horizontal drag SHALL change its hue.

#### Scenario: Plain drag changes saturation [hue_on_image_sat]

- **WHEN** the on-image tool drags horizontally over a chromatic pixel without
  modifiers
- **THEN** the sampled range's saturation changes and the preview updates

#### Scenario: Ctrl drag changes hue [hue_on_image_hue]

- **WHEN** the on-image tool drags horizontally over a chromatic pixel with
  Ctrl or Cmd held
- **THEN** the sampled range's hue changes and the preview updates

### Requirement: Colorize presets

The Hue/Saturation Preset menu SHALL include Colorize-based Sepia and Cyanotype
built-ins alongside the established master-only looks. Applying a built-in
preset SHALL reset ranges and bands to the preset's state.

#### Scenario: Colorize presets apply [hue_colorize_presets]

- **WHEN** Sepia and Cyanotype are chosen in the Hue/Saturation dialog
- **THEN** Colorize is enabled with their hue and saturation, and choosing a
  master-only preset disables Colorize and clears range edits
