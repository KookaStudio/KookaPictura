
## ADDED Requirements

### Requirement: Duotone retains the original gray and derives ink coverage

A Duotone Options conversion SHALL accept only a nonempty 8-bit Grayscale
source or a supported flat editable Duotone. It SHALL flatten Grayscale
artwork against white, retain its resulting single 8-bit gray plane and use
the original plane when changing Duotone options. Per-ink transfer curves use
13 fixed input positions in increasing shadow density, with 0% at gray 255
and 100% at gray 0. The converter SHALL use exact control values and linear
interpolation between defined points. An overprint color SHALL affect only
the working preview.

#### Scenario: Ink curves map gray to density [duo_ink_density]
- **WHEN** identity and custom curves process white, midtone and black samples and a full set of control values
- **THEN** the endpoints and defined control values match and intermediate tints interpolate independently for each ink

#### Scenario: Combined display colors do not alter ink coverage [duo_preview_overprints]
- **WHEN** a combination color changes or the number of active inks changes
- **THEN** the preview follows the active ink settings and the retained gray and each unchanged ink curve are preserved

#### Scenario: Ineligible conversion leaves source unchanged [duo_refusal]
- **WHEN** Duotone is requested on a non-Grayscale or higher-depth source or with invalid settings
- **THEN** the operation is refused without mutating the document

### Requirement: Supported Duotone can convert into named spot plates

Converting a supported Duotone to Multichannel SHALL publish one channel-owned
spot plate per ink, in ink order, retaining the ink names and display colors.
Samples SHALL encode full ink as 0 and paper as 255, with density from each
ink curve. Existing valid extra channels and metadata SHALL remain attached
subject to the channel capacity. The converter SHALL refuse an unavailable
plate conversion without mutating the source.

#### Scenario: Every supported ink count becomes spot plates [duo_to_plates]
- **WHEN** one- through four-ink Duotones are converted to Multichannel
- **THEN** each ink has its own correctly named, colored and curved plate, with no change from overprint settings

#### Scenario: Existing extra-channel identifiers stay attached [duo_plate_identifiers]
- **WHEN** a Duotone with extra channels is converted to Multichannel
- **THEN** existing identifiers SHALL follow their channels, and new spot plates SHALL receive distinct identifiers

#### Scenario: Spot conversion can be undone [duo_plates_undo]
- **WHEN** a supported Duotone is converted to Multichannel and undone
- **THEN** the original settings, gray data, mode and appearance return

#### Scenario: Leaving Duotone selects gray or visible tint [duo_exit_modes]
- **WHEN** a supported Duotone is converted to Grayscale or RGB
- **THEN** Grayscale uses its retained gray and RGB uses its visible tint
