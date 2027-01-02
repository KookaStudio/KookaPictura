# tools/brush-preset-libraries Specification

## Purpose

Define the docked brush browser, legacy brush decoding and library exchange, and brush settings restoration.

## Requirements

### Requirement: Persistent brush browser

The application SHALL expose a Brush Presets dock with six display formats, stroke preview, selection, editing and library commands using the same brushes as the options bar.

#### Scenario: Browse shared brushes

- **WHEN** a user opens Brush Presets, changes display mode, hovers over and selects a brush
- **THEN** the preview follows the hovered row and selection updates the active brush while the panel stays available

### Requirement: Brush library interchange

The preset library SHALL support legacy computed and sampled records, recognized erodible settings and brush dynamics and best-effort v10.1 export while bounding decoded data.

#### Scenario: Legacy records

- **WHEN** a v1 or v2 brush set is loaded
- **THEN** computed geometry and sample pixels survive and malformed lengths are rejected

#### Scenario: Exchange brushes

- **WHEN** a set with sampled and procedural brushes is saved as ABR and loaded again
- **THEN** names, sample data and descriptor options survive

#### Scenario: Apply erodible and dynamic settings

- **WHEN** a brush with erodible settings and dynamics is saved and selected again
- **THEN** the active tip recovers its media and dynamic controls
