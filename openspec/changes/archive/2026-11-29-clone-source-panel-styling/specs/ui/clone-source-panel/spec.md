# Spec Delta

## ADDED Requirements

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
