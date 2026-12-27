# ui/shell-accessibility Specification

## Purpose

Make the desktop editor operable with assistive technology and adaptable to visual and motion sensitivities.

## Requirements

### Requirement: Accessible editor
The shell SHALL expose named controls across panels, tools and dialogs and a document canvas through QAccessible.

#### Scenario: Control semantics
- **WHEN** a panel, tool or dialog is shown
- **THEN** assistive clients can query its labels, roles and states

#### Scenario: Canvas information
- **WHEN** a document receives focus or changes
- **THEN** clients can read zoom, tool, active layer and selection bounds

#### Scenario: Desktop bridge
- **WHEN** a Linux screen reader navigates the editor
- **THEN** it announces control and document information through AT-SPI

### Requirement: Visual accommodations
Interface preferences SHALL persist contrast, colour-independent cues, reduced motion and Tab navigation independently.

#### Scenario: Visual modes
- **WHEN** visual modes are enabled
- **THEN** the shell shows contrasting text and focus, overlays include non-hue cues and decorative movement stops and Tab advances focus

### Requirement: Dedicated light artwork
The desktop SHALL provide contrast-adjusted light SVGs for all glyphs and bindings, retaining detail and semantic colour.

#### Scenario: Light artwork
- **WHEN** a light theme replaces a dark theme
- **THEN** existing icons use their light artwork and cached dark pixels cannot leak through
