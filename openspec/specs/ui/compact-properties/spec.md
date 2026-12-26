# ui/compact-properties Specification

## Purpose

Define the compact contextual Properties pages for documents, layers, adjustment controls, masks, and shape paths.

## Requirements

### Requirement: Compact contextual Properties

Properties SHALL use accessible icon headers, compact scrollable pages and fixed action footers where applicable. Unsupported actions SHALL be disabled.

#### Scenario: Open Document [documentSectionsAndActions]
- **WHEN** Open Document
- **THEN** Canvas, Rulers and Grids, Guides and Quick Actions appear

#### Scenario: Select a pixel layer [pixelSectionsAndActions]
- **WHEN** Select a pixel layer
- **THEN** Transform, Align and Distribute and Quick Actions appear

#### Scenario: Inspect all 16 adjustment pages at 280 px [compactAdjustmentPages]
- **WHEN** Inspect all 16 adjustment pages at 280 px
- **THEN** The compact editors fit and preserve their settings

#### Scenario: Inspect Hue, Color Balance, Black and White and Channel Mixer [coloredTracks]
- **WHEN** Inspect Hue, Color Balance, Black and White and Channel Mixer
- **THEN** The tracks show contextual colors

#### Scenario: Edit Levels, Curves and Threshold [tonalEditors]
- **WHEN** Edit Levels, Curves and Threshold
- **THEN** Compact tonal controls update the document

#### Scenario: Edit and reverse a gradient [gradientMapEditing]
- **WHEN** Edit and reverse a gradient
- **THEN** The gradient updates and unsupported Dither has a disabled tooltip

#### Scenario: Open Masks on an unmasked layer and add a mask [emptyMaskCreation]
- **WHEN** Open Masks on an unmasked layer and add a mask
- **THEN** Refinements activate only with a mask and the footer stays outside the scroller

#### Scenario: Select a shape and add a pixel mask [shapePathControls]
- **WHEN** Select a shape and add a pixel mask
- **THEN** Shape Path has a thumbnail and protected geometry with a separate pixel mask

#### Scenario: Selected Background [selectedBackground]
- **WHEN** a Background is selected or every layer is deselected in an open document
- **THEN** Document controls appear in both cases

#### Scenario: Effective vector coverage [vectorCoverage]
- **WHEN** a user loads a vector mask into a selection
- **THEN** the selection follows mask inversion, density and feathering

#### Scenario: Current Path selection [currentPathMask]
- **WHEN** a user adds a vector mask from Properties with a current path or uses Layer > Vector Mask > Current Path
- **THEN** the mask uses that path and Properties shows its editor

#### Scenario: Refinement availability [maskAvailability]
- **WHEN** multiple layers are selected
- **THEN** refinements requiring a single layer are disabled, including Color Range

#### Scenario: maskColorRange
- **WHEN** a single layer mask is targeted and Color Range is available
- **THEN** accepting replaces its pixels with the previewed range in one undo state, leaving the document selection intact
- **AND** cancellation or a stale target does not edit the document
