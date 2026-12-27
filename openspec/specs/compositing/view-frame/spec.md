# compositing/view-frame Specification

## Purpose

Provide a headless display frame whose cached pixels and damage can be checked independently of Qt.

## Requirements

### Requirement: Tiled display frame
The renderer SHALL own the display pyramid, damage account and display revisions without requiring Qt.

#### Scenario: Bounded repair
- **WHEN** a refreshed region is folded into a populated frame
- **THEN** level zero and every reduced level match a fresh build byte for byte

#### Scenario: Clipped damage
- **WHEN** a change crosses a document edge
- **THEN** damage reports the in-bounds change once, excluding repair padding

#### Scenario: Solo coverage
- **WHEN** a frame rebuilds with a soloed mask
- **THEN** its mask levels display opaque stored grayscale coverage independently of the composite

#### Scenario: Rebuild invalidations
- **WHEN** a full rebuild supersedes a live preview, GPU stroke, pending present or solo mask
- **THEN** the outcome identifies those states and tells the adapter whether the solo target disappeared

#### Scenario: Stroke display lifecycle
- **WHEN** a layer receives its first dab, the stroke commits and undo restores the prior document
- **THEN** the painted pixels appear immediately, stay through commit and revert on restore
