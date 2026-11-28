# Spec Delta

## ADDED Requirements

### Requirement: Independent saved sampler readouts

The Info panel SHALL show one compact readout cell per saved Color Sampler, numbered and ordered to match the canvas markers. For one through four samplers the cells SHALL flow in two columns when their content fits and one column otherwise, with no clipped content. No sampler cells SHALL be visible when there are no samplers or no document. Each cell SHALL show its number, document position and that marker's own composite sample, and SHALL refresh when its marker or document content changes, including each marker position update during a drag and the final position on release. Cursor movement or leaving the canvas SHALL NOT replace or blank saved sampler values. Cells for markers outside the document SHALL show their position and a blank value. Existing cursor readouts SHALL retain their behavior.

#### Scenario: Ordered responsive cells [isr_layout]
- **WHEN** one through four samplers are placed and the Info panel is resized from a width that fits two cells to a narrower width
- **THEN** each marker has one numbered cell in canvas order, flowing from two columns to one without clipping

#### Scenario: Stable marker values [isr_stable]
- **WHEN** the pointer moves away or leaves the canvas after two samplers are placed over different colours
- **THEN** each cell retains its own position and sampled value while cursor readouts follow the pointer

#### Scenario: Editing and marker changes [isr_updates]
- **WHEN** document pixels or sampler positions change, a marker is deleted, or a document is switched or closed
- **THEN** cells refresh to the active document's marker count, positions, numbering and values without stale data

#### Scenario: Marker outside document [isr_outside]
- **WHEN** a saved sampler lies outside the current image bounds
- **THEN** its numbered cell retains the position and displays no colour value

### Requirement: Per-sampler supported colour modes and depths

Each sampler cell SHALL independently offer a menu containing Actual Color, RGB, Grayscale, HSB, CMYK, Lab and Total Ink using the existing Info conversions and numeric locale. It SHALL offer 8-, 16- and 32-bit display depths with the existing formatting: 16-bit fallback scales the 8-bit sample, and 32-bit Actual Color, RGB and Grayscale use native scene samples when available, otherwise the existing scaled fallback. It SHALL NOT present Proof Color or active-layer Opacity as sampler-specific values. Each numbered slot defaults to RGB at 8-bit; its mode and depth SHALL remain independent of the cursor readouts and other slots for the panel session, including across refreshes and document switches. After deletion renumbers samplers, settings follow the displayed number. These settings SHALL NOT require on-disk persistence.

#### Scenario: Independent supported modes [isr_modes]
- **WHEN** two sampler cells are assigned different supported colour modes
- **THEN** each displays the corresponding conversion of its own pixel, independently of the other cell and cursor readouts, and neither Proof Color nor Opacity is offered

#### Scenario: Depth and native HDR [isr_depth]
- **WHEN** a sampler selects 16-bit on an 8-bit sample and 32-bit RGB on a document with native HDR scene data
- **THEN** the first uses the existing scaled 8-bit formatting and the second shows its own native scene values

#### Scenario: Slot settings survive refresh and reindex [isr_settings]
- **WHEN** a cell's mode and depth are changed, the document is refreshed or switched, and samplers are deleted or added
- **THEN** each displayed number uses its own panel-session settings without changing the cursor blocks
