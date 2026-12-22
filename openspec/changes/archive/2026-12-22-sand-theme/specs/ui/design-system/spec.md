# Spec Delta

## ADDED Requirements

### Requirement: Sand theme family

The theme SHALL provide a Sand family in addition to the dark, light, and
midnight families. Sand SHALL use the same token keys and four brightness levels
as the other families, with warm light sand surfaces and dark-brown text and
icons. Its default-level palette SHALL use the reference palette: chrome/panel
surface `#f1e3d3`, menu bar `#ce9b78`, header/recessed `#e2cfb7`, workspace
`#decfbb`, layers/list field `#d6c2a7`, middle panel `#decdb5` through
`surface-panel`, color-panel footer `#d4bb9f` through `surface-color-footer`,
options bar `#f1e3d3`, selected layer row `#e1c7ae` through `layer-selected`
with dark `#3a2e22` selected-row text, and selection `#b96a2b`. The Sand options
bar SHALL match the chrome surface and have an orange bottom edge (`#ffa348`)
through the `border-options-bar` token, while the other families' options-bar
values remain unchanged. Sand SHALL derive its brightness levels in the light
direction and SHALL use the light-family dark select chevron. Edit >
Preferences > General > Theme SHALL list Dark, Light, Midnight, and Sand;
choosing Sand SHALL apply it immediately, persist `themeFamily = 3`, restore
across restarts, show the moon theme-toggle icon, and invalidate icon caches so
icons and custom-painted widgets follow. The developer design-system browser
SHALL offer Sand as a family, and `--dump-theme` SHALL include the Sand family
with every level.

#### Scenario: Sand palette roles are consistent [ds_sand_palette]

- **WHEN** the Sand family is resolved at any brightness level
- **THEN** it exposes every role key the other families expose, its surfaces are
  warm and lighter than its dark text and icons, its default-level chrome,
  menu bar, header, workspace, list field, middle panel, color-panel footer,
  selected layer row, options bar, and selection match the reference palette,
  its derived shades differ from their base tokens, and the other families'
  default-level values are unchanged

#### Scenario: Sand options bar has the orange edge [ds_sand_options_bar]

- **WHEN** Sand is applied at any brightness level
- **THEN** the `QToolBar#optionsBar` rule uses `surface-options-bar` for the
  background and `border-options-bar` for the 1 px bottom edge, and the Sand
  edge token is orange at every level while remaining distinct from the surface

#### Scenario: Theme selector applies and persists Sand [ds_sand_selector]

- **WHEN** Edit > Preferences > General is opened and Sand is chosen in the
  Theme selector, then the application restarts
- **THEN** the selector lists Dark, Light, Midnight, and Sand, choosing Sand
  applies its stylesheet immediately, `themeFamily` persists as `3`, and the
  restarted window restores Sand with the moon theme icon and its icon colours

#### Scenario: Sand supports the brightness levels [ds_sand_levels]

- **WHEN** the brightness level changes while Sand is active
- **THEN** Sand remains the active family, its four levels are distinct, and
  its stylesheet selects the light-family dark chevron asset

#### Scenario: Theme dump includes Sand [ds_sand_dump]

- **WHEN** the application is run with `--headless --dump-theme`
- **THEN** the JSON `families` array contains `dark`, `light`, `midnight`, and
  `sand`, each with all brightness levels and the same token keys

#### Scenario: Design-system browser previews Sand [ds_sand_browser]

- **WHEN** the design-system browser is opened and Sand is selected in its
  Family control
- **THEN** the application switches to Sand and the Foundations pages paint the
  Sand token colours, and closing the browser restores the previous family
