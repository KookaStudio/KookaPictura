# ui/info-before-after-readouts Specification

## Purpose
Define the paired before/after color values the Info panel shows for the pointer and
the color samplers while an adjustment is previewed or edited.

## Requirements

### Requirement: Info before and after values in adjustment dialogs

While an Image > Adjustments dialog previews its adjustment, each value of the
Info panel's color readouts and of every color sampler SHALL read
`before/after`: the value without the adjustment, a slash, and the value with
it, in the readout's own color mode and depth. This SHALL include samplers
outside the visible canvas section and adjustments that target a layer mask or
a Smart Object. The Opacity readout SHALL stay a single value, and a filter
dialog's preview SHALL NOT pair the values.

#### Scenario: A dialog pairs the pointer and sampler values [iba_dialog]

- **WHEN** a Brightness/Contrast dialog with Preview on changes the picture beneath the
  pointer and beneath a sampler
- **THEN** both readouts read `before/after`, the first value being the picture
  before the dialog and the second the previewed picture

#### Scenario: Values follow the color mode [iba_modes]

- **WHEN** an adjustment is previewed and a readout is set to Grayscale, 16-bit,
  or Opacity
- **THEN** Grayscale and 16-bit read pairs in that mode and depth, and Opacity
  reads one value

#### Scenario: A sampler outside the visible section [iba_section]

- **WHEN** Variations previews only the visible section and a sampler lies
  outside it
- **THEN** the pair matches the picture before and after the adjustment is
  applied to the whole layer

#### Scenario: A filter preview stays single [iba_filter]

- **WHEN** a filter previews on the canvas
- **THEN** the readouts read single values

### Requirement: Info before and after values in the Properties panel

While an adjustment layer is being edited in the Properties panel, the same
readouts SHALL read `before/after`, where before is the picture when the edit
began. The values SHALL return to single readings when the edit commits.

#### Scenario: Editing an adjustment layer [iba_properties]

- **WHEN** a Properties slider changes an adjustment layer and the edit then
  commits
- **THEN** the readouts pair the picture when the edit began with the picture
  now, and read the new single value after the commit

#### Scenario: Pausing during a slider drag [iba_pause]

- **WHEN** a Properties slider is dragged and held still for longer than the
  panel's commit delay
- **THEN** the readouts stay paired and no history state is added until the
  button is released, which adds one

#### Scenario: Editing off the display-only path [iba_exact]

- **WHEN** a Properties slider moves while a mask is soloed, so each step
  composites the exact picture
- **THEN** the readouts pair the values at every step of the edit

#### Scenario: Esc during an edit [iba_escape]

- **WHEN** a Properties adjustment edit is abandoned with Esc
- **THEN** the readouts read the single value they had before the edit

### Requirement: Info values revert when the preview ends

When a dialog is cancelled or its Preview is turned off, the Info readouts SHALL
return to single values of the picture without the adjustment.

#### Scenario: Cancel and Preview off [iba_cancel]

- **WHEN** a dialog's Preview is turned off, turned on again, and the dialog is
  cancelled
- **THEN** the readouts are single while Preview is off, paired while it is on,
  and the original single values after Cancel

### Requirement: Info pointer readout during dialogs

While a dialog blocks the main window, the Info panel's pointer readouts SHALL
follow the pointer over the canvas, and the active tool SHALL NOT receive the
move.

#### Scenario: Hovering the canvas behind a dialog [iba_hover]

- **WHEN** the pointer moves over the canvas while a modal dialog is open
- **THEN** the Info panel reads the position beneath the pointer and the canvas
  reports no pointer move to the tools
