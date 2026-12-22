# Spec Delta

## ADDED Requirements

### Requirement: Flamingo theme family

The theme SHALL provide a Flamingo family in addition to the dark, light,
midnight, sand, and business-class families. Flamingo SHALL use the same token
keys and four brightness levels as the other families, with light-gray surfaces
and dark charcoal text and icons. Its default-level palette SHALL use the
reference palette: chrome/panel surface `#e4e4e4`, workspace `#d9d9d9`,
header/recessed `#d9d2e1`, panel surface `#dcd9e1`, menu bar `#d9d2e1`,
color-panel footer `#d8cedf`, selected layer row `#d8cedf` with dark `#2b2b2b`
selected-row text, purple selection `#8e5fae`, pink accent `#d96aa0`, link
`#7d4f9c`, and lavender section borders (`border` `#c3b2d6`, `border-header`
`#c3b2d6`, `border-subtle` `#d4c7df`, `border-column` `#cbc0d8`,
`border-options-bar` `#c3b2d6`). Flamingo SHALL derive its brightness levels in
the light direction and SHALL use the light-family dark select chevron.
Edit > Preferences > General > Theme SHALL list Dark, Light, Midnight, Sand,
Business Class, and Flamingo; choosing Flamingo SHALL apply it immediately,
persist `themeFamily = 5`, restore across restarts, show the moon theme-toggle
icon, and invalidate icon caches so icons and custom-painted widgets follow.
The developer design-system browser SHALL offer Flamingo as a family, and
`--dump-theme` SHALL include the Flamingo family with every level. The other
families' default-level values and border widths SHALL remain unchanged.

#### Scenario: Flamingo palette roles are consistent [ds_flamingo_palette]

- **WHEN** the Flamingo family is resolved at any brightness level
- **THEN** it exposes every role key the other families expose, its surfaces
  are light gray with dark text and icons, its default-level chrome, workspace,
  header, panel, menu bar, color-panel footer, selected layer row, selection,
  accent, link, and lavender border tokens match the reference palette, its
  derived shades differ from their base tokens, and the other families'
  default-level values and border widths are unchanged

#### Scenario: Flamingo keeps tabs and fields borderless and sections lavender [ds_flamingo_borders]

- **WHEN** the Flamingo stylesheet is resolved at any brightness level
- **THEN** `QTabBar::tab`, `QTabBar#acrTabBar::tab`, and
  `QTabBar#panelTabBar::tab` have zero-width borders, the shared input rule,
  workspace switcher, layers filter fields, and numeric-field arrow separator
  have zero-width borders, and the menu bar top rule, status bar top rule,
  options bar bottom edge, workspace frame line, panel column and tools column
  borders, and panel-group frame use the lavender border tokens, with the
  lavender tokens distinct from their surfaces at that level

#### Scenario: Theme selector applies and persists Flamingo [ds_flamingo_selector]

- **WHEN** Edit > Preferences > General is opened and Flamingo is chosen in the
  Theme selector, then the application restarts
- **THEN** the selector lists Dark, Light, Midnight, Sand, Business Class, and
  Flamingo, choosing Flamingo applies its stylesheet immediately, `themeFamily`
  persists as `5`, and the restarted window restores Flamingo with the moon
  theme icon and its icon colours

#### Scenario: Flamingo supports the brightness levels [ds_flamingo_levels]

- **WHEN** the brightness level changes while Flamingo is active
- **THEN** Flamingo remains the active family, its four levels are distinct,
  its tabs and fields stay borderless, its section borders stay lavender, and
  its stylesheet selects the light-family dark chevron asset

#### Scenario: Theme dump includes Flamingo [ds_flamingo_dump]

- **WHEN** the application is run with `--headless --dump-theme`
- **THEN** the JSON `families` array contains `dark`, `light`, `midnight`,
  `sand`, `business-class`, and `flamingo`, each with all brightness levels and
  the same token keys

#### Scenario: Design-system browser previews Flamingo [ds_flamingo_browser]

- **WHEN** the design-system browser is opened and Flamingo is selected in its
  Family control
- **THEN** the application switches to Flamingo and the Foundations pages paint
  the Flamingo token colours, and closing the browser restores the previous
  family
