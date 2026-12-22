# Spec Delta

## ADDED Requirements

### Requirement: Corrosion theme family

The theme SHALL provide a Corrosion family in addition to the dark, light,
midnight, sand, business-class, and flamingo families. Corrosion SHALL use the
same token keys and four brightness levels as the other families, with dark
earthy brown surfaces, light warm text and icons, and muted rust/copper
accents. Its default-level palette SHALL use the reference palette: workspace
`#423834`, chrome/panel surface `#7d7060`, menu bar `#453934`, header
`#65584e`, recessed `#62564b`, layers/list field `#746759`, middle panel
`#7b7260`, color-panel footer `#6e6255`, selected layer row `#95887b` with
light selected-row text `#f7f2ea`, selection `#8a5a3c`, accent `#c47b4a`,
content link `#d6a878`, options bar `#7d705e` with dark-brown bottom edge
`#625649`, primary border `#5a4e44`, header border `#5b4f45`, subtle border
`#6a5d51`, column border `#65584e`, and tab border `#5c5046`. Corrosion SHALL
derive its brightness levels in the dark direction, keep its palette earthy
and toned down at every level, and use the dark-family light select chevron.
Edit > Preferences > General > Theme SHALL list Dark, Light, Midnight, Sand,
Business Class, Flamingo, and Corrosion; choosing Corrosion SHALL apply it
immediately, persist `themeFamily = 6`, restore across restarts, show the sun
theme-toggle icon, and invalidate icon caches so icons and custom-painted
widgets follow. The developer design-system browser SHALL offer Corrosion as a
family, and `--dump-theme` SHALL include the Corrosion family with every level.
The other families' default-level values and border widths SHALL remain
unchanged.

#### Scenario: Corrosion palette roles are consistent [ds_corrosion_palette]

- **WHEN** the Corrosion family is resolved at any brightness level
- **THEN** it exposes every role key the other families expose, its surfaces
  are warm earthy brown and darker than its light text and icons, its
  default-level workspace, chrome, menu bar, header, recessed strip, field,
  middle panel, color-panel footer, selected layer row, selection, accent,
  link, and borders match the reference palette, its derived shades differ
  from their base tokens, and the other families' default-level values and
  border widths are unchanged

#### Scenario: Corrosion options bar has the earthy edge [ds_corrosion_options_bar]

- **WHEN** Corrosion is applied at any brightness level
- **THEN** the `QToolBar#optionsBar` rule uses `surface-options-bar` for the
  background and `border-options-bar` for the 1 px bottom edge, and the edge
  token is dark brown and distinct from the taupe surface at every level

#### Scenario: Theme selector applies and persists Corrosion [ds_corrosion_selector]

- **WHEN** Edit > Preferences > General is opened and Corrosion is chosen in
  the Theme selector, then the application restarts
- **THEN** the selector lists Dark, Light, Midnight, Sand, Business Class,
  Flamingo, and Corrosion, choosing Corrosion applies its stylesheet
  immediately, `themeFamily` persists as `6`, and the restarted window restores
  Corrosion with the sun theme icon and its icon colours

#### Scenario: Corrosion supports the brightness levels [ds_corrosion_levels]

- **WHEN** the brightness level changes while Corrosion is active
- **THEN** Corrosion remains the active family, its four levels are distinct,
  its earthy palette and borders stay toned down, and its stylesheet selects
  the dark-family light chevron asset

#### Scenario: Theme dump includes Corrosion [ds_corrosion_dump]

- **WHEN** the application is run with `--headless --dump-theme`
- **THEN** the JSON `families` array contains `dark`, `light`, `midnight`,
  `sand`, `business-class`, `flamingo`, and `corrosion`, each with all
  brightness levels and the same token keys

#### Scenario: Design-system browser previews Corrosion [ds_corrosion_browser]

- **WHEN** the design-system browser is opened and Corrosion is selected in
  its Family control
- **THEN** the application switches to Corrosion and the Foundations pages
  paint the Corrosion token colours, and closing the browser restores the
  previous family
