## MODIFIED Requirements

### Requirement: Gamut warning appearance preferences
Preferences SHALL offer an opaque warning colour chosen with the standard
Pictura Color Picker and warning opacity from 0 to 100 percent in Transparency
& Gamut. The warning opacity SHALL be shown as a horizontal slider beside a
numeric field, and the two controls SHALL stay in step. The default SHALL be
medium grey at 100 percent. Accepted preferences SHALL persist and cancellation
SHALL restore the previous appearance.

#### Scenario: Warning preferences can be accepted or cancelled [gamut_prefs]

- **WHEN** the user changes warning appearance and accepts, then tries another change and cancels
- **THEN** the accepted values survive reopening Preferences and the cancelled values do not apply

#### Scenario: Gamut warning colour opens the Pictura picker [gamut_prefs_picker]

- **WHEN** the user clicks the Gamut warning colour swatch
- **THEN** the standard Pictura Color Picker opens and an accepted colour updates the swatch

#### Scenario: Warning opacity slider and numeric field follow each other [gamut_prefs_slider]

- **WHEN** the Warning opacity spin box or its slider is changed
- **THEN** the other control shows the same percentage and Apply saves that opacity
