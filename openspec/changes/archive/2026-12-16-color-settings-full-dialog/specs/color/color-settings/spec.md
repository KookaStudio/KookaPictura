## ADDED Requirements

### Requirement: Color Settings exposes Gray and Spot working spaces and discovered profiles

The Color Settings dialog SHALL show the fixed sRGB RGB working space and
working-space pickers for CMYK, Gray, and Spot. The Gray picker SHALL offer
Gray Gamma 1.8, Gray Gamma 2.2 (the default), and sGray; the Spot picker SHALL
offer Dot Gain 10% through 40% in 5% steps (default Dot Gain 20%); the CMYK
picker SHALL keep Photocraft Coated CMYK as its default. The dialog SHALL also
show a Gray incoming-profile policy picker with Off, Preserve Embedded
Profiles, and Convert to Working Gray. More Options SHALL reveal bidirectional
ICC profiles installed in the standard Linux ICC directories that match the
picker's colour space; a non-bidirectional or wrong-space profile SHALL NOT be
offered. The selected profile identifiers and Gray policy SHALL persist as
application preferences and reopen in the dialog. The CMYK working-profile
bytes SHALL reach the view and its picker.

#### Scenario: The dialog offers Gray and Spot working spaces [cs_working_spaces]

- **WHEN** Color Settings is opened with no stored profile preference
- **THEN** RGB reads sRGB IEC61966-2.1, Gray reads Gray Gamma 2.2, Spot reads Dot Gain 20%, and the Gray policy reads Preserve Embedded Profiles

#### Scenario: The working spaces and Gray policy persist [cs_working_spaces_persist]

- **WHEN** Gray is set to Gray Gamma 1.8, Spot to Dot Gain 30%, the Gray policy to Convert to Working Gray, and the dialog is accepted, then the session is saved and reloaded
- **THEN** the stored preferences and a reopened dialog report those values

#### Scenario: More Options reveals installed profiles [cs_installed_profiles]

- **WHEN** a bidirectional CMYK profile is installed in an XDG ICC directory and More Options is pressed
- **THEN** the profile appears in the CMYK picker, while a non-bidirectional or wrong-space profile does not

### Requirement: Color Settings saves and loads `.csf` files

The Color Settings dialog SHALL provide Save and Load actions for `.csf` files.
Save SHALL write the dialog's current working profiles, policies, conversion
options, ask toggles, and Blend Text Colors Using Gamma values. Load SHALL
apply a decoded `.csf` to the dialog controls without persisting it until OK.
Preserve and Off policies, the Gray policy, the ask toggles, and the text-gamma
values SHALL round-trip through a Pictura private `PtCs` tag while the evidenced
standard tags carry the working profiles, Convert policies, rendering intent,
black-point compensation, and dither. A malformed `.csf` SHALL report an error
and leave the dialog values unchanged. A `.csf` missing a working profile SHALL
load the default placeholder for that space and report the missing field.

#### Scenario: A custom configuration round-trips through `.csf` [cs_csf_round_trip]

- **WHEN** a custom configuration with Gray and Spot profiles, Preserve and Off policies, Perceptual intent, black-point compensation off, dither off, mismatch ask on, and text gamma off at 1.80 is saved and loaded into a fresh dialog
- **THEN** every control matches the saved values and accepting the dialog persists them

#### Scenario: A malformed `.csf` is refused [cs_csf_invalid]

- **WHEN** Load is given a file that is not a valid CSF container
- **THEN** Load reports an error and the dialog's current values are unchanged

#### Scenario: A `.csf` missing a profile uses a placeholder [cs_csf_missing_profile]

- **WHEN** a valid `.csf` has no working Gray profile tag
- **THEN** Load selects the default Gray profile and reports the missing field without failing
