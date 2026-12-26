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
