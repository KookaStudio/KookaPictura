# Spec Delta

## MODIFIED Requirements

### Requirement: Per-sampler supported colour modes and depths

Each sampler cell SHALL independently offer a menu containing Actual Color, RGB, Grayscale, HSB, CMYK, Lab and Total Ink using the existing Info conversions and numeric locale. It SHALL offer 8-, 16- and 32-bit display depths with the existing formatting: 16-bit fallback scales the 8-bit sample, and 32-bit Actual Color, RGB and Grayscale use native scene samples when available, otherwise the existing scaled fallback. It SHALL NOT present Proof Color or active-layer Opacity as sampler-specific values. A sampler's mode and depth SHALL be that sampler's document data: a new sampler starts at Actual Color and 8-bit, the setting stays with the sampler when deletion renumbers the samplers, each document shows its own samplers' settings, and the settings are saved with the document's samplers (`codec/psd-color-sampler-resources`). Changing a sampler's mode or depth SHALL NOT record a history state or mark the document modified, and SHALL NOT change the cursor readouts or other samplers.

#### Scenario: Independent supported modes [isr_modes]
- **WHEN** two sampler cells are assigned different supported colour modes
- **THEN** each displays the corresponding conversion of its own pixel, independently of the other cell and cursor readouts, and neither Proof Color nor Opacity is offered

#### Scenario: Depth and native HDR [isr_depth]
- **WHEN** a sampler selects 16-bit on an 8-bit sample and 32-bit RGB on a document with native HDR scene data
- **THEN** the first uses the existing scaled 8-bit formatting and the second shows its own native scene values

#### Scenario: Slot settings survive refresh and reindex [isr_settings]
- **WHEN** sampler #2's mode and depth are changed, sampler #1 is deleted, another document is shown, and a new sampler is placed there
- **THEN** the renumbered #1 keeps #2's former mode and depth, the new sampler reads Actual Color at 8-bit, the cursor blocks are unchanged, and the setting change adds no history state and leaves the document unmodified

#### Scenario: Settings survive save and reopen [isr_settings_saved]
- **WHEN** a sampler is set to Lab at 16-bit and the document is saved as a PSD and reopened
- **THEN** the reopened document's sampler cell reads Lab at 16-bit
