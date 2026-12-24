# ui/clone-source-panel Specification

## Purpose
The Clone Source panel: clone-source transform and offset controls.

## Requirements

### Requirement: Clone source transform

`pictura_paint::stamp::StampSource::transformed` SHALL map each destination
pixel to its source through the inverse of a scale (W / H, negative for Flip
Horizontal / Vertical) followed by a counter-clockwise rotation about the
point the offset was measured at, sampling the source bilinearly and leaving
a pixel unchanged when its source is off the image. An identity transform
SHALL behave exactly as the untransformed source.

#### Scenario: Flip mirrors about the anchor

- **WHEN** a mark lies 6 px right of the source point and Flip Horizontal is on
- **THEN** it paints 6 px left of the anchor

#### Scenario: Rotation is counter-clockwise on screen

- **WHEN** the source is rotated 90°
- **THEN** a mark right of the source point paints above the anchor

### Requirement: Clone Source panel

`Window > Panels > Clone Source` SHALL show or hide a Clone Source panel with five source slots, each keeping its own Alt-clicked source, measured offset, and transform; Clone Stamp and Healing Brush SHALL use the active slot. The panel SHALL show the offset as destination minus source (editable once the slot has a source), W and H (with Maintain Aspect Ratio on by default), Rotate, Flip Horizontal, Flip Vertical, and Reset Transform (100 % / 100 % / 0°, no flips). The frame controls SHALL remain shown disabled as not implemented.

#### Scenario: Slots keep their own sources

- **WHEN** the user Alt-clicks in slot 2 and strokes in empty slot 1
- **THEN** the stroke is refused without a history state

#### Scenario: Flip and offset through the panel

- **WHEN** Flip Horizontal is pressed and a stroke starts 35 px right of the source
- **THEN** the cloned pixels mirror about the stroke start and Offset X reads 35

### Requirement: Clone Stamp panel toggles

The Clone Stamp options bar SHALL carry Toggle the Brush panel and Toggle the
Clone Source panel buttons after the tip fields; each SHALL show its panel when
hidden and hide it when shown.

#### Scenario: A toggle flips the panel

- **WHEN** Toggle the Brush panel is clicked twice
- **THEN** the Brush panel's visibility changes and then returns to what it was

### Requirement: Clone source overlay controls

The panel SHALL offer Show Overlay, Auto Hide, Clipped, Opacity from 0 to 100%, Normal/Darken/Lighten/Difference mode, and Invert. Each slot SHALL retain its own overlay settings for the session, initially with Show Overlay, Clipped and Auto Hide enabled, Invert disabled, 100% opacity and Normal mode. Changes SHALL update the preview without changing document pixels or history.

#### Scenario: Overlay controls and slot settings

- **WHEN** the user changes each overlay control, switches slots and returns
- **THEN** the controls show the first slot's retained values and the document and history are unchanged

#### Scenario: Preview inside the brush by default [clone_default_hover]

- **WHEN** a user Alt-clicks with Clone Stamp or sampled Healing Brush and hovers over another part of the image
- **THEN** the sampled pixels SHALL appear inside the brush tip before painting, leaving the area outside it unchanged
- **AND** disabling Show Overlay SHALL stay effective on resampling in that slot

#### Scenario: Preview an open Healing Brush donor [clone_other_document]

- **WHEN** Healing Brush uses a sample from another compatible open document
- **THEN** the preview SHALL use that document and disappear when its source closes

#### Scenario: Crosshair while sampling [clone_alt_crosshair]

- **WHEN** Alt is held to sample with Clone Stamp or sampled Healing Brush
- **THEN** only the crosshair SHALL appear, with no brush outline or donor pixels
- **AND** releasing Alt SHALL restore the ordinary preview without pointer movement, while losing focus SHALL clear transient feedback

#### Scenario: Hide sampled preview during navigation [clone_pan_preview]

- **WHEN** a Clone Stamp or sampled Healing Brush preview is visible and the user holds Space or pans with the middle button
- **THEN** the preview SHALL disappear immediately and stay hidden during navigation, including pending source updates
- **AND** when navigation ends the preview SHALL follow the current pointer in the updated view, respecting Alt, canvas leave and focus loss

### Requirement: Clone source overlay preview

When Show Overlay is enabled, Clone Stamp and Healing Brush SHALL preview the active valid source at the pointer on the canvas using the same source mapping, offset and transform as their sampling. A missing or invalid source, an inactive tool, or a pointer outside the canvas SHALL show no preview. The preview SHALL not become document pixels. Source transparency SHALL be respected. Before the initial stroke establishes an offset, the source anchor SHALL align with the pointer; thereafter the aligned setting SHALL determine mapping as it does for painting.

#### Scenario: Preview follows each tool and source mapping

- **WHEN** a source is sampled and the pointer moves with Clone Stamp or Healing Brush, including after an aligned stroke and with a source transform
- **THEN** the preview follows the corresponding sampled pixels and changes neither pixels nor history

#### Scenario: Non-aligned mapping across strokes

- **WHEN** the user switches alignment and starts a subsequent non-aligned stroke with Clone Stamp or Healing Brush
- **THEN** the preview reanchors at the source before the stroke and follows that stroke’s mapping while painting, rather than using a previous offset

#### Scenario: Healing Brush samples a transformed source

- **WHEN** the active slot has a source transform and the user paints with Healing Brush
- **THEN** the healing operation samples through that transform and the preview uses the same mapping

#### Scenario: Missing source and tool changes

- **WHEN** the active slot lacks a valid source, the pointer leaves the canvas, or a different tool is active
- **THEN** no source preview is drawn

#### Scenario: Auto Hide during painting

- **WHEN** Auto Hide is enabled and a stroke is pressed then released or cancelled
- **THEN** the preview is hidden during the stroke and returns afterwards while otherwise eligible

#### Scenario: Clip to the brush footprint

- **WHEN** Clipped is enabled with a small brush
- **THEN** the preview appears only within the current brush footprint; disabling Clipped restores the visible source area

### Requirement: Overlay appearance

The preview SHALL invert source RGB before blending when Invert is on, preserving source alpha. It SHALL use standard channel formulas for Normal, Darken, Lighten and Difference and composite the result at the selected opacity. Opacity zero SHALL hide the preview without discarding settings. These formulas are an approximation, not verified CS6 parity.

#### Scenario: Opacity and blend modes

- **WHEN** each blend mode and opacity including zero is applied to known source and destination colors
- **THEN** the preview reflects the specified mode and opacity and zero opacity leaves the canvas appearance unchanged

#### Scenario: Transparent source appearance

- **WHEN** the source contains fully transparent and partially transparent pixels, including with Invert and reduced opacity
- **THEN** the preview preserves source alpha, showing the backdrop through transparent pixels and compositing partial coverage correctly

#### Scenario: Gray alignment preview

- **WHEN** identical opaque source and destination pixels are shown with Normal, 50% opacity, Invert on, and Clipped off
- **THEN** they appear neutral gray within rounding tolerance

### Requirement: Clone Source dock presentation

The Clone Source panel SHALL use the shared dock surface throughout its scroll area, viewport and content across supported themes. It SHALL present five compact icon source selectors with distinct visible slot identities, accessible names, tooltips and visible selected and keyboard focus states. Offset X/Y, scale W/H with aspect link and flip actions, angle and reset, disabled Frame Offset and Lock Frame, and overlay controls SHALL be grouped by function in a Pictura-native layout. Icon-only actions SHALL have accessible names and tooltips and use theme-appropriate icon colors.

#### Scenario: Shared themed surface

- **WHEN** the panel is shown under each supported theme
- **THEN** the scroll area, viewport and content present the same dock surface without a contrasting field-colored background

#### Scenario: Accessible source and transform icons

- **WHEN** the user navigates the five source selectors and icon-only transform actions by keyboard or assistive technology and changes the theme with the panel open
- **THEN** each source has a distinct visible slot identity, each action has a meaningful accessible name and tooltip, the active source and keyboard focus are visible, and the icons and states remain visible and appropriately tinted in each supported theme

#### Scenario: Grouped controls at narrow size

- **WHEN** the dock is narrowed to the scaled normal dock minimum and its viewport is shortened, including with enlarged font metrics or UI scale
- **THEN** the dock remains at the requested width and its viewport fits within it, the functional groups remain distinguishable, and every control can be reached and read without overlapping or being clipped, using scrolling when needed

#### Scenario: Styled controls retain behavior

- **WHEN** the user selects sources, edits offsets and transforms, and changes overlay settings
- **THEN** the existing slot-specific state and controller behavior are preserved, reset restores the transform, and Frame Offset and Lock Frame remain disabled
