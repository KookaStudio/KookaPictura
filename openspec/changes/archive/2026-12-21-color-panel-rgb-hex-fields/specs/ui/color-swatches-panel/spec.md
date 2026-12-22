## ADDED Requirements

### Requirement: Color panel RGB and hex fields

The Color panel SHALL show the active foreground or background colour as an
editable hexadecimal field and editable R, G, and B channel fields below the
colour field and ramp. Editing any field SHALL update the active colour, and
the fields SHALL follow the active swatch and any other colour change.

#### Scenario: RGB fields edit the active swatch [cp_rgb_fields_edit_active]

- **WHEN** the user changes the R, G, or B field in the Color panel
- **THEN** the active foreground or background colour becomes that RGB value, the other fields update, and the inactive colour is unchanged

#### Scenario: Hex field edits the active swatch [cp_hex_field_edits_active]

- **WHEN** the user enters a six-digit hex value with or without a `#`/`0x` prefix, or commits a three-digit shorthand, in the Color panel hex field
- **THEN** the active colour becomes that value and the RGB and hex fields show the canonical uppercase digits, while invalid or incomplete input restores the current colour

#### Scenario: Fields follow active swatch and external colour changes [cp_fields_follow_state]

- **WHEN** the active swatch changes or the foreground or background colour is changed from another control
- **THEN** the hex and RGB fields show the active colour
