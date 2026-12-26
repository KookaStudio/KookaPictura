## ADDED Requirements

### Requirement: Scale positioned style patterns

The style scaler SHALL multiply the tile scale and both pixel offsets of each eligible Pattern Overlay and Bevel Texture by the same factor, rounding offsets to whole pixels without changing the link or depth.

#### Scenario: Scale enabled patterns [scale-patterns]
- **WHEN** Scale Effects applies 50% to enabled patterns
- **THEN** tile scales and offsets halve, including negative offsets, and disabled patterns retain their placement

#### Scenario: Resize stored patterns [resize-patterns]
- **WHEN** Image Size halves a document with Scale Styles selected
- **THEN** stored pattern scales and offsets halve even on disabled effects
