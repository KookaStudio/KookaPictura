## MODIFIED Requirements

### Requirement: Color panel swatches open the picker

A single click on the Color panel's foreground or background swatch SHALL make
that swatch active without opening a dialog. A double-click on either swatch
SHALL make it active and open the Color Picker with its current colour.
Accepting the picker SHALL set the active swatch to the chosen colour;
cancelling SHALL leave the colour unchanged.

#### Scenario: Color panel swatch click selects the active swatch [cp_swatch_click_selects]

- **WHEN** the user single-clicks the Color panel's background swatch
- **THEN** the background becomes the active swatch and no Color Picker opens

#### Scenario: Color panel swatch opens the picker

- **WHEN** the user double-clicks the Color panel's foreground swatch and accepts a new colour in the picker
- **THEN** the picker was opened for the foreground and the shared foreground colour becomes the accepted colour
