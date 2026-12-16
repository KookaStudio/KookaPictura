# color-settings Specification

## Purpose
The incoming-profile policy that decides how an embedded profile is honoured on open, and its Color Settings UI.

## Requirements

### Requirement: An incoming-profile policy decides how an embedded profile is honoured on open

`pictura-color` SHALL expose `Policy { Off, Preserve, Convert }` for an opened
RGB or CMYK document's embedded ICC profile, defaulting to `Preserve`. The policy
SHALL be an application preference, not a document or history state. The
application's RGB working space SHALL remain sRGB. `pictura-codec` SHALL expose
`read_psd_with_options(bytes: &[u8], options: &OpenOptions) -> Result<Document,
PsdError>`, where `OpenOptions` carries the policy, an optional working RGB
profile (sRGB when absent), an optional working CMYK profile (the bundled
Photocraft Coated CMYK when absent), and the `ConversionOptions` used by any
policy conversion. `read_psd_with(bytes, policy)` SHALL remain the library
convenience for callers that supply no working profiles.

For an RGB document carrying a resource `1039` that parses as a non-sRGB ICC
profile:

- `Preserve` SHALL leave the composite and every layer's pixel bytes unchanged,
  SHALL keep resource `1039`, and SHALL set `Document.document_icc` to the
  embedded profile bytes so the display converts it to the sRGB working space.
- `Convert` SHALL convert the composite and every layer's color channels to sRGB
  with relative-colorimetric intent and the configured options, record the
  embedded bytes in `Document.source_icc`, remove resource `1039`, and leave
  `document_icc` `None`.
- `Off` SHALL leave the pixel bytes unchanged, remove resource `1039`, and leave
  the document untagged (`document_icc` and `source_icc` both `None`).

For a CMYK document, the composite and layer CMYK planes are normalized to the
engine's RGB working mode, and the retained source planes remain available for a
save:

- `Preserve` SHALL decode the retained CMYK planes through the embedded CMYK
  profile, or through the working CMYK profile when the file has no embedded
  profile, keep resource `1039` as the document's CMYK profile, record no
  `source_icc`, and leave the retained CMYK planes unchanged. The normalized
  pixels are sRGB, so `document_icc` SHALL be `None`.
- `Convert` SHALL decode the retained CMYK planes, then re-encode them through a
  CMYK-to-CMYK transform from the embedded profile (or the working CMYK profile
  when the file is untagged) to the working CMYK profile, replace resource `1039`
  with the working CMYK profile, record the embedded bytes (when present) in
  `source_icc`, and set the working RGB to the decode of the re-encoded planes.
- `Off` SHALL decode the retained CMYK planes with the documented profile-free
  approximation, remove resource `1039`, and leave the document untagged.

The library convenience `read_psd_with` SHALL use the embedded CMYK profile when
present and the documented profile-free fallback for an untagged CMYK file, so a
caller with no working CMYK profile keeps the historical behaviour. A Grayscale
document, an RGB document with no profile or an sRGB profile, or an RGB document
with an undecodable profile SHALL be unchanged under every policy. `read_psd(bytes)`
SHALL remain equivalent to `read_psd_with(bytes, Policy::Convert)` for callers
that do not supply a policy.

#### Scenario: Preserve keeps the embedded profile and its pixels

- **WHEN** an RGB file with a non-sRGB ICC profile is read with `Policy::Preserve`
- **THEN** the composite and layer pixels are byte-identical to the file's, resource `1039` still holds the embedded bytes, and `document_icc` is the embedded profile

#### Scenario: Convert matches the existing normalisation

- **WHEN** the same RGB file is read with `Policy::Convert`
- **THEN** the pixels are the sRGB conversion within one LSB of lcms2, resource `1039` is removed, `source_icc` holds the embedded bytes, and `document_icc` is `None`

#### Scenario: Off ignores the profile

- **WHEN** the same RGB file is read with `Policy::Off`
- **THEN** the pixels are byte-identical to the file's, resource `1039` is removed, and the document is untagged

#### Scenario: A profile-less or sRGB file is unchanged

- **WHEN** an RGB file with no profile or an sRGB profile is read under any policy
- **THEN** the pixels and resources are unchanged and `document_icc` is `None`

#### Scenario: A Grayscale file is unchanged

- **WHEN** a Grayscale file with a non-sRGB profile is read under any policy
- **THEN** the pixels and resources are unchanged

#### Scenario: CMYK Preserve keeps the embedded profile and retained planes

- **WHEN** a CMYK file with an embedded CMYK profile is read with `Policy::Preserve` and the working CMYK profile is Photocraft Coated CMYK
- **THEN** the working RGB pixels are the profile-aware decode of the retained CMYK planes, resource `1039` still holds the embedded CMYK profile, the retained CMYK planes are byte-identical, `document_icc` is `None`, and `source_icc` is `None`

#### Scenario: CMYK Convert re-encodes into the working CMYK profile

- **WHEN** the same CMYK file is read with `Policy::Convert`
- **THEN** the retained CMYK planes are the CMYK-to-CMYK conversion into the working CMYK profile, resource `1039` holds the working CMYK profile, `source_icc` holds the embedded bytes, and the working RGB is the profile-aware decode of the re-encoded planes

#### Scenario: CMYK Off uses the profile-free fallback

- **WHEN** the same CMYK file is read with `Policy::Off`
- **THEN** the working RGB is the documented profile-free CMYK-to-RGB conversion, resource `1039` is removed, and the document is untagged

#### Scenario: An untagged CMYK file uses the working profile

- **WHEN** a CMYK file with no embedded profile is opened by the application with `Policy::Preserve` or `Policy::Convert`
- **THEN** the working RGB is decoded through the working CMYK profile and resource `1039` carries that working profile after Convert

#### Scenario: The library convenience keeps the profile-free fallback for untagged CMYK

- **WHEN** `read_psd_with` is called on an untagged CMYK file with no working CMYK profile supplied
- **THEN** the pixels use the documented profile-free fallback

### Requirement: The policy is persisted and applied when the application opens a file

The application SHALL persist the RGB incoming-profile policy as an application
preference, default it to `Preserve`, and pass it to `read_psd_with` when it
opens a document, so an open honours the configured policy. Changing it SHALL NOT
create a history state.

#### Scenario: The default policy is Preserve

- **WHEN** the application is started with no stored preference
- **THEN** the reported incoming policy is Preserve

#### Scenario: A stored policy survives a restart

- **WHEN** the policy is set to Convert and the session is saved and reloaded
- **THEN** the reported incoming policy is Convert

#### Scenario: Opening uses the configured policy

- **WHEN** the policy is Preserve and a file with a non-sRGB embedded profile is opened
- **THEN** the opened document keeps the embedded profile (`document_icc` is set) rather than being converted

### Requirement: Color Settings exposes the incoming policy

The application SHALL enable `Edit > Color Settings…` whenever the application
is running and SHALL open a dialog that shows the fixed sRGB RGB working space;
a CMYK working-space picker whose default is Photocraft Coated CMYK; separate
RGB and CMYK incoming-profile policy pickers (`Off` / `Preserve Embedded
Profiles` / `Convert to Working RGB` or `Convert to Working CMYK`); the profile
mismatch and missing-profile ask toggles; and the conversion options (engine
`Little CMS 2`, rendering intent, black-point compensation, and dither). The
dialog SHALL keep the existing More Options button and its Blend Text Colors
Using Gamma controls. The dialog SHALL open showing the stored values. On OK the
choices SHALL be persisted; on Cancel no preference SHALL change.

#### Scenario: The dialog edits the policy

- **WHEN** Color Settings is opened, the RGB policy is changed to Off, and the dialog is accepted
- **THEN** the reported RGB incoming policy is Off and the RGB working space reads sRGB

#### Scenario: The dialog edits the CMYK policy

- **WHEN** the CMYK policy is changed to Preserve Embedded Profiles and the dialog is accepted
- **THEN** the reported CMYK incoming policy is Preserve Embedded Profiles

#### Scenario: The dialog edits the conversion options

- **WHEN** the intent is changed to Perceptual, black-point compensation is cleared, and the dialog is accepted
- **THEN** the stored conversion options report Perceptual with black-point compensation off

#### Scenario: The ask toggles are persisted

- **WHEN** the mismatch ask toggle is enabled and the dialog is accepted
- **THEN** reopening Color Settings shows the mismatch ask toggle enabled

#### Scenario: Cancelling changes nothing

- **WHEN** any policy, working space, ask toggle, or conversion option is changed in the dialog and the dialog is rejected
- **THEN** every reported setting is unchanged

### Requirement: Color Settings exposes Blend Text Colors Using Gamma

The Color Settings dialog SHALL have a More Options button that reveals
Advanced Controls holding a Blend Text Colors Using Gamma checkbox and a gamma
value field (1.00–2.20, two decimals). Both SHALL open showing the stored
setting, default on at 1.45; the value field SHALL be disabled while the
checkbox is off. On OK the application SHALL store both as application
preferences, apply them to the compositor, and recomposite every open document
without recording a history state. On Cancel nothing SHALL change.

#### Scenario: The advanced controls default to on at 1.45 [cs_text_gamma_default]

- **WHEN** Color Settings is opened with no stored preference and More Options is pressed
- **THEN** the Blend Text Colors Using Gamma checkbox is checked, the value reads 1.45, and the controls are visible

#### Scenario: OK applies and recomposites [cs_text_gamma_apply]

- **WHEN** a document holds a type layer, the checkbox is cleared in Color Settings, and the dialog is accepted
- **THEN** the canvas composite of the type layer changes, the history count does not, and reopening the dialog shows the checkbox cleared

#### Scenario: OK applies a gamma value [cs_text_gamma_value]

- **WHEN** a document holds a type layer and the gamma value is set to 1.80 in Color Settings and accepted
- **THEN** the type's edges darken relative to 1.45, the history count does not change, the stored value is 1.80, and reopening the dialog shows 1.80

#### Scenario: The setting survives a restart [cs_text_gamma_persist]

- **WHEN** the gamma is set to off at 1.80 and the session is saved and reloaded
- **THEN** the loaded session reports off at 1.80

### Requirement: Conversion options are persisted and applied

The application SHALL persist the rendering intent, black-point-compensation
flag, and dither flag as application preferences separate from any document. It
SHALL apply the rendering intent and the black-point-compensation flag to the
incoming Convert policy, Convert to Profile, and the picker's working-CMYK
evaluation, and the dither flag to the incoming Convert policy and Convert to
Profile. Dither SHALL NOT apply to the picker, which evaluates a single colour
rather than a plane. Changing them SHALL NOT create a history state or mark a
document dirty; it SHALL affect subsequent conversions only.

#### Scenario: The defaults match CS6

- **WHEN** the application starts with no stored conversion preference
- **THEN** the reported intent is Relative Colorimetric, black-point compensation is on, and dither is on

#### Scenario: A stored option survives a restart

- **WHEN** the intent is set to Perceptual and the session is saved and reloaded
- **THEN** the reported intent is Perceptual

#### Scenario: Changing an option is not a document edit

- **WHEN** an option is changed with a document open
- **THEN** the document's history count and dirty state are unchanged

#### Scenario: The picker follows a changed option [cs_picker_follows_options]

- **WHEN** the rendering intent or black-point compensation changes
- **THEN** the picker's CMYK readout and gamut alert change to that option's
  conversion, and the document's history count and dirty state are unchanged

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

### Requirement: Open applies the policy of the file's colour model

When the application opens a PSD/PSB, JPEG, TIFF, PNG, JPEG 2000, or AVIF file,
it SHALL apply the stored RGB policy to an RGB file, the stored CMYK policy to a
CMYK file, and the stored Gray policy to a Grayscale file. A one-shot answer from
a profile warning SHALL replace the policy of that file's model for that open
only. A library caller that supplies only one policy SHALL have it applied to
every model.

#### Scenario: A CMYK file uses the CMYK policy [open_cmyk_policy]

- **WHEN** the RGB policy is Preserve, the CMYK policy is Off, and a CMYK PSD with an embedded CMYK profile is opened
- **THEN** the document carries no resource `1039` and no original profile, as the Off policy requires

#### Scenario: A Grayscale file uses the Gray policy [open_gray_policy_by_model]

- **WHEN** the RGB policy is Convert, the Gray policy is Preserve, and a Grayscale PSD with a Gray Gamma 1.8 profile is opened
- **THEN** the pixels are unchanged and the document keeps Gray Gamma 1.8

#### Scenario: A library caller's single policy applies to every model [open_single_policy]

- **WHEN** `read_psd_with_options` is called with only `policy` set to Off on a Grayscale PSD carrying a Gray profile
- **THEN** the profile is dropped as the Off policy requires

### Requirement: The Gray policy decides a Grayscale file's profile on open

Opening a Grayscale file SHALL honour the Gray policy. Preserve SHALL keep the
pixels and record the embedded Gray profile as the document's profile and
resource `1039`. Convert SHALL transform the composite, every layer's gray
channel, and any 16-bit native store from the embedded Gray profile to the
working Gray with the stored conversion options, tag the working Gray, and
record the embedded bytes as the original profile; a file already in the
working Gray SHALL keep its pixels. Off SHALL keep the pixels, remove resource
`1039`, and record no profile. An untagged Grayscale file SHALL open untagged
under every policy. A JPEG 2000 or AVIF Grayscale file SHALL stay Grayscale. A
raster whose embedded Gray profile is decoded to RGB pixels SHALL have its
pixels transformed from that Gray profile to sRGB unless the policy is Off.

#### Scenario: Preserve keeps the embedded Gray profile [gray_open_preserve]

- **WHEN** a Grayscale PSD tagged Gray Gamma 1.8 is opened with the Gray policy Preserve
- **THEN** the gray values are unchanged and the document's profile and resource `1039` are Gray Gamma 1.8

#### Scenario: Convert transforms to the working Gray [gray_open_convert]

- **WHEN** a Grayscale PSD tagged Gray Gamma 1.8 is opened with the Gray policy Convert and the working Gray is Gray Gamma 2.2
- **THEN** each gray value equals the lcms2 Gray Gamma 1.8 → Gray Gamma 2.2 conversion within one level, the document is tagged Gray Gamma 2.2, and the original profile is Gray Gamma 1.8

#### Scenario: Convert of a 16-bit file converts the native store [gray_open_convert_16]

- **WHEN** a 16-bit Grayscale PSD tagged Gray Gamma 1.8 is opened with the Gray policy Convert
- **THEN** the retained 16-bit gray samples equal the 16-bit lcms2 conversion to the working Gray within one 8-bit level

#### Scenario: Off drops the Gray profile [gray_open_off]

- **WHEN** a Grayscale PSD tagged Gray Gamma 1.8 is opened with the Gray policy Off
- **THEN** the gray values are unchanged, resource `1039` is absent, and no profile is recorded

#### Scenario: An untagged Grayscale file stays untagged [gray_open_untagged]

- **WHEN** an untagged Grayscale PSD is opened with the Gray policy Convert
- **THEN** the gray values are unchanged and the document has no profile

#### Scenario: A JPEG 2000 gray file stays Grayscale under Convert [gray_open_jpeg2000]

- **WHEN** a Grayscale JPEG 2000 file tagged Gray Gamma 1.8 is opened in the application with the Gray policy Convert
- **THEN** the document is Grayscale, tagged with the working Gray, and its values are the lcms2 conversion within one level

#### Scenario: A gray-tagged raster decoded to RGB is converted to sRGB [gray_open_raster]

- **WHEN** a gray JPEG tagged Gray Gamma 1.8 is opened with the Gray policy Preserve
- **THEN** the RGB document's pixels equal the lcms2 Gray Gamma 1.8 → sRGB conversion within one level and the original profile is Gray Gamma 1.8

### Requirement: The working Gray and Spot spaces reach display and ink previews

The application SHALL register the selected working Gray and Spot profiles with
the codec whenever Color Settings is applied. With no registration, the gray
display and the dot-gain curve SHALL be identities. The Spot profile's dot gain
SHALL apply to the preview of each Multichannel spot plate and to the Photoshop
PDF writer's Duotone preview colours, while the stored
channel samples and the written ink values SHALL NOT change. The dot-gain
preview is an approximation and SHALL be documented as one.

#### Scenario: Dot gain darkens a mid-tone plate preview [spot_plate_dot_gain]

- **WHEN** a Multichannel document has one black spot plate at 50% ink and the Spot space is Dot Gain 30%
- **THEN** its preview is darker than with Dot Gain 10%, fully clear and fully inked pixels are unchanged, and the plate's stored samples are identical

#### Scenario: No registration leaves previews unchanged [spot_identity_default]

- **WHEN** no Spot space is registered
- **THEN** the Multichannel preview equals the preview without dot gain byte for byte

#### Scenario: Dot gain reaches the PDF Duotone preview [spot_pdf_duotone]

- **WHEN** a Duotone document is written as Photoshop PDF with Dot Gain 30% and again with Dot Gain 10%
- **THEN** the mid-tone preview colours in the Duotone lookup differ, darker for 30%, while the ink amounts written are equal

#### Scenario: Color Settings registers the selected spaces [spot_gray_registered]

- **WHEN** Color Settings is accepted with Gray Gamma 1.8 and Dot Gain 30%
- **THEN** the codec's registered working Gray is Gray Gamma 1.8 and its registered Spot is Dot Gain 30%
