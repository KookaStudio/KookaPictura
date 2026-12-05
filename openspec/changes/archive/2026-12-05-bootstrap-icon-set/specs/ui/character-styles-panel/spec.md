# ui/character-styles-panel delta

## MODIFIED Requirements

### Requirement: The Character Styles icon is bundled and recorded

The Character Styles panel icon SHALL use the command id
`window.panels.characterStyles` as its icon id, SHALL be bundled through the Qt
resource, SHALL resolve through `icon(id)` like every other panel icon, and
SHALL be recorded in `assets/icons/bootstrap-map.json` and the provenance register.

#### Scenario: The panel icon is registered [character_styles_icon]

- **WHEN** `icon("window.panels.characterStyles")` is requested at 16 px and the provenance guard runs
- **THEN** the icon is non-null and the asset has a recorded provenance entry
