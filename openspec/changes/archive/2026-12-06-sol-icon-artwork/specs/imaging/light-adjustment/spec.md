## MODIFIED Requirements

### Requirement: Light panel icon

The Adjustments panel's Light tile SHALL use the bundled
`adjustments.light` lightbulb. It SHALL be distinct from the theme's sun
glyph and recorded in the icon provenance map.

#### Scenario: The Light icon resolves [light_icon_resolves]

- **WHEN** the Light tile and the theme sun icon are requested
- **THEN** both render, and their glyphs differ
