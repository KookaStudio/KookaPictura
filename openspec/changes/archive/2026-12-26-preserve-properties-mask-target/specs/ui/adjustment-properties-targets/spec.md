## ADDED Requirements

### Requirement: Properties mask editor continuity

Properties SHALL keep the selected editor through edits to the same layer and select the correct edit target after mask conversion.

#### Scenario: Layer continuity [layerContinuity]
- **WHEN** a user edits or moves a masked adjustment
- **THEN** the selected editor follows that layer and a replacement at the same path opens on content

#### Scenario: Convert a vector mask [convertMask]
- **WHEN** a user rasterizes an ordinary vector mask with or without a raster mask
- **THEN** the resulting layer mask combines existing coverage and becomes the selected editor and paint target

#### Scenario: Section focus [sectionFocus]
- **WHEN** a user activates a Properties section by mouse or keyboard
- **THEN** the header remains keyboard accessible and a mouse click leaves canvas shortcuts available
