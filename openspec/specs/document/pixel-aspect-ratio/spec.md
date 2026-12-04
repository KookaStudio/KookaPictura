# document/pixel-aspect-ratio Specification

## Purpose
Store the width-to-height ratio of a document's pixels and preview its corrected presentation without resampling the image.

## Requirements

### Requirement: Pixel aspect metadata

View SHALL allow the active document to be assigned a square, built-in video,
or custom pixel aspect ratio. A changed ratio SHALL create one metadata history
entry. Choosing the current ratio SHALL leave history unchanged. PSD and PSB
SHALL preserve the ratio using image resource 1064. Missing, nonfinite, and nonpositive values
SHALL read as square. Changing the ratio SHALL preserve raster dimensions and
pixel values.

#### Scenario: Ratio changes are metadata edits [par_metadata]

- **WHEN** the user assigns a non-square ratio, chooses it again, undoes and redoes
- **THEN** one entry records the change, undo and redo restore their respective ratios, and image dimensions and pixels remain the same

#### Scenario: Native files retain ratio without disturbing resources [par_roundtrip]

- **WHEN** PSD or PSB with a ratio is saved and reopened, or its ratio resource is missing or malformed
- **THEN** a valid value round-trips with unrelated resources intact and missing or malformed values display as square

### Requirement: Pixel ratio presets

The View pixel aspect menu SHALL offer built-in ratios for square pixels and
common SD and HD video formats, and SHALL mark the active ratio. A user SHALL
be able to name and assign a custom ratio from 0.01 to 100 and delete named
presets. The menu SHALL show the active ratio even after its preset is removed.
Preset management SHALL persist across launches. Reset SHALL offer restoration
of default presets with or without keeping custom entries. Cancelling a dialog
SHALL keep both the list and the document unchanged.

#### Scenario: Named ratios are reusable and persist [par_presets]

- **WHEN** the user creates a named factor, uses it in another document, reopens Pictura and deletes it
- **THEN** it is available before deletion and any document already assigned that factor retains it afterwards

#### Scenario: Reset and cancel preserve the intended presets [par_reset]

- **WHEN** the user removes a default, adds a custom entry, and selects cancel, restore defaults and keep custom, and then restore defaults alone in separate reset operations
- **THEN** cancel leaves the list unchanged, the first restore recovers the default and keeps the custom entry, and the second restore removes the custom entry

### Requirement: Per-view correction

The correction command SHALL be enabled for an active non-square document.
Correction SHALL start enabled in a newly opened non-square view. Toggling
correction SHALL affect the active canvas independently of other windows,
without changing the ratio or history. With correction enabled, the canvas
viewport, document-anchored overlays and image-coordinate tools SHALL use the assigned ratio on the
document's horizontal axis before view rotation, with the presentation factor
bounded by the canvas geometry limits for extreme native values. Fit SHALL include
the rotated bounds of a corrected view. With correction disabled,
the canvas SHALL show uncorrected square pixels.

#### Scenario: Two views can differ without changing the document [par_views]

- **WHEN** two windows show a non-square document and the user disables correction in one
- **THEN** that window shows square pixels, the other stays corrected, and the stored ratio and history stay unchanged

#### Scenario: Fit and pointer coordinates use the corrected geometry [par_geometry]

- **WHEN** a non-square canvas is fitted, rotated and used to pick a known document point
- **THEN** the fit includes the corrected width and image-to-widget and widget-to-image coordinates agree, and representable native ratios outside the custom-entry range use the stored factor

#### Scenario: Document overlays track corrected pixels [par_overlays]

- **WHEN** a corrected canvas showing grid lines and a document-anchored outline is rotated
- **THEN** the overlays remain aligned with the same document coordinates
