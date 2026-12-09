# imaging/light-adjustment delta

## MODIFIED Requirements

### Requirement: Light panel icon

The Adjustments panel's Light tile SHALL use the icon id `adjustments.light`,
mapped in `the archived stock-art map` to the same upstream sun glyph
as `theme.sun`, and bundled in `assets/pictura.qrc`.

#### Scenario: The Light icon resolves [light_icon_resolves]

- **WHEN** `icon("adjustments.light")` is requested and the icon provenance guard
  runs
- **THEN** a non-null icon is returned, and both IDs record the same upstream sun source
