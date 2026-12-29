# codec/preset-libraries Delta

## MODIFIED Requirements

### Requirement: Photoshop preset library import

The codec SHALL decode at least one evidenced Photoshop-compatible variant of each listed format into ordered, named entries with usable typed payloads. It SHALL document the supported version, record and field coverage, and available export for each format. Unsupported records or settings SHALL be reported with the available record name, section, or offset. Duplicate names SHALL preserve separate records in file order.

| Format | Required usable payload |
|---|---|
| `.aco` and `.ase` | Named swatches with source color model and components for supported RGB, CMYK, Lab, and Gray encodings |
| `.abr` | Sampled brush tips from versions 6, 7, 9 and 10, subversions 1 and 2, with their linked names and supported tip settings |
| `.grd` | Named solid gradients with color and opacity stops, locations and midpoints, including supported foreground/background references |
| `.asl` | Named layer styles with supported effects and their values |
| `.pat` | Named RGB and Grayscale tiles with a pattern identifier, dimensions and pixels |
| `.shc` | Named contours with control points and supported corner flags |
| `.csh` | Named vector paths with original bounds, subpaths and Bézier controls |
| `.tpl` | Named presets for supported existing tools with a tool identifier and mapped option values |

#### Scenario: Each format decodes usable preset entries [preset_codec_import]

- **WHEN** independently generated libraries using the supported Photoshop encodings are decoded
- **THEN** each format returns entries in file order with intact names and the typed values in its required payload

#### Scenario: Partial import reports skipped or partially mapped entries [preset_codec_partial]

- **WHEN** a library contains both independently decodable entries and unsupported records or fields
- **THEN** the result contains the usable entries and reports the unsupported records or fields, identifying their location when available

#### Scenario: Invalid files fail safely [preset_codec_invalid]

- **WHEN** a probe or import encounters a wrong type, unknown version, invalid length or count, excessive nesting, or a truncated payload
- **THEN** it returns a diagnostic and does not read past a record boundary, panic, or allocate in proportion to an unchecked value

#### Scenario: Every modern brush file version decodes its sampled tips [preset_codec_abr_versions]

- **WHEN** a sampled brush library of version 6, 7, 9 or 10 and subversion 1 or 2 is decoded
- **THEN** each brush keeps its name and its own tip pixels, an empty section is not reported, and any other version is rejected with its number
