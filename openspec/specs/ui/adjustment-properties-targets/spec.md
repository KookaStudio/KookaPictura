# ui/adjustment-properties-targets Specification

## Purpose

Navigate from adjustment controls to the active adjustment layer's masks in Properties.

## Requirements

### Requirement: Adjustment target switches

Properties SHALL offer labelled, keyboard-accessible header icons for adjustment content and Masks. The Masks page SHALL provide separate pixel and vector selectors with one active editor and creation controls for missing masks. Changing targets SHALL finish pending edits and preserve layer selection.

#### Scenario: Keyboard navigation between adjustment and mask
- **WHEN** a user edits Levels and activates Layer Mask and then Adjustment with the keyboard
- **THEN** Properties shows the layer mask controls and restores the edited Levels controls on the same layer

#### Scenario: Separate vector and pixel masks
- **WHEN** a Curves layer has both masks and the user selects each mask button
- **THEN** only the selected mask's controls appear and deleting it restores its creation control

#### Scenario: Layers controls the active page
- **WHEN** the user clicks adjustment and mask thumbnails in Layers and then changes layers
- **THEN** Properties checks the corresponding button and offers the new layer’s corresponding controls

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
