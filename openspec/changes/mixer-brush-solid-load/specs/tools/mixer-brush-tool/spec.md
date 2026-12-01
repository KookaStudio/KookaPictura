## ADDED Requirements

### Requirement: Mixer Brush sampled load

The Current Brush Load menu SHALL provide a checkable Load Solid Colors Only option, initially off. Alt-click SHALL capture the visible composite under the brush tip, independent of Sample All Layers. Samples outside the document are transparent; partial transparency SHALL contribute in proportion to alpha. An entirely transparent sample SHALL leave the previous load unchanged. When enabled the sampled load SHALL be a uniform representative colour; when disabled it SHALL retain spatial colour variation. Loading foreground colour, Load Brush and Clean Brush SHALL replace or clear the sampled load. The load SHALL carry between strokes unless replaced or cleaned. The sampling operation SHALL NOT create a history entry.

#### Scenario: Solid sampled load [mx_load_solid]
- **WHEN** Load Solid Colors Only is enabled and a multicolour area is sampled and painted with Wet 0
- **THEN** the painted load has one uniform colour

#### Scenario: Varying sampled load [mx_load_texture]
- **WHEN** Load Solid Colors Only is disabled and the same multicolour area is sampled and painted with Wet 0
- **THEN** the painted load retains colour variation

#### Scenario: Load option and replacement [mx_load_controls]
- **WHEN** the menu option is toggled and a sampled load is replaced by foreground, Load Brush, or Clean Brush
- **THEN** the option reflects its setting and no sampled variation remains in the replacement load

#### Scenario: Sample All Layers pickup remains available [mx_load_sample_all]
- **WHEN** a wet Mixer stroke samples visible lower layers with Sample All Layers enabled and is repeated with it disabled
- **THEN** only the enabled stroke picks up the lower layers while both strokes paint the active layer

#### Scenario: Sample edges and transparent area [mx_load_edges]
- **WHEN** a load samples a partially transparent area at the document edge, then an entirely transparent area
- **THEN** the first uses alpha-weighted visible colour and the second leaves the load unchanged

#### Scenario: Load carries and creates no history [mx_load_carry]
- **WHEN** a varying load is sampled from the visible composite and used for consecutive dry strokes without clean or reload
- **THEN** both strokes preserve the load variation and sampling itself creates no history state

#### Scenario: Large sampled loads remain bounded [mx_load_bounded]
- **WHEN** a large varying load or a large wet uniform bristle load is used
- **THEN** the carried pigment representation remains bounded while preserving sampled variation

### Requirement: Mixer Brush numeric shortcuts

When the Mixer Brush owns canvas keyboard input, digit keys SHALL set Wet, Shift+digit SHALL set Flow, and Alt+Shift+digit SHALL set Mix using the standard paint percentage digit convention. A quick unmodified 00 SHALL set Wet and Mix to zero. The controls SHALL reflect the resulting values. Text input and shortcuts belonging to other tools SHALL remain unaffected. Mixer digit shortcuts SHALL NOT change layer opacity or fill or create layer history entries; the layer shortcuts SHALL remain functional in their own scope.

#### Scenario: Mixer numeric controls [mx_shortcuts]
- **WHEN** a Mixer user enters digits without modifiers, with Shift, and with Alt+Shift
- **THEN** Wet, Flow, and Mix respectively change and their controls reflect the values

#### Scenario: Quick zero reset [mx_zero]
- **WHEN** a Mixer user enters unmodified 00 in quick succession
- **THEN** Wet and Mix both become zero

#### Scenario: Layer shortcut collisions [mx_shortcut_collision]
- **WHEN** Mixer digit shortcuts are used on the canvas and layer shortcuts are used in their own scope
- **THEN** Mixer shortcuts change no layer opacity, fill or history, and the layer shortcuts remain functional

#### Scenario: Shortcut scope [mx_shortcut_scope]
- **WHEN** a text field has focus or a different tool is active
- **THEN** Mixer shortcuts do not intercept the input

## MODIFIED Requirements

### Requirement: Mixer Brush mixing is an approximation

Adobe's Mixer Brush mixing and dry-out math is closed. The engine SHALL be documented as behavioural parity only, naming its limits: an approximated sampled load, a tip-weighted mean pickup, and photorust's rates and preset values. The Dry, Moist and Very Wet settings SHALL order by how much canvas colour a stroke carries.

#### Scenario: Presets order by wetness [mx_preset_order]

- **WHEN** the same red brush strokes from a blue band into white at Dry, Moist and Very Wet settings
- **THEN** Dry lays down pure red, Moist carries blue into the stroke, and Very Wet leaves the stroke with no red tint from the brush
