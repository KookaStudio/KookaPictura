## ADDED Requirements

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
