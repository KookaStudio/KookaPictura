# Spec Delta

## MODIFIED Requirements

### Requirement: Business Class theme family

The theme SHALL provide a Business Class family in addition to the dark, light,
midnight, and sand families. Business Class SHALL use the same token keys and
four brightness levels as the other families, with dark charcoal surfaces,
light text and icons, and yellow/gold borders separating the main UI sections.
Its default-level palette SHALL use the reference palette: workspace `#1f2125`,
chrome/panel surface `#2e3034`, menu bar `#2d2f33`, header/recessed
`#252728`, layers/list field `#282a2e`, middle panel `#2e3034`, color-panel
footer `#292b2f`, selection `#4e4f53`, selected layer row `#4e4f53` with light
selected-row text `#f5f5f5`, options bar `#2e3034`, primary border `#bdac50`,
header border `#bdac50`, subtle border `#7a7242`, options-bar bottom edge
`#bdac50`, neutral column border `#3f4247`, neutral panel-tab border
`#3f4247`, and neutral disabled-control border `#4a4d52`. The menu bar and
status bar SHALL carry top rules using the `border-header` and `border-subtle`
tokens, the options bar and workspace frame line SHALL use the yellow border
tokens, and the panel column, tools column, panel tabs, and disabled controls
SHALL use the neutral `border-column`, `border-tab`, and `border-disabled`
tokens rather than yellow. Business Class SHALL derive its brightness levels
in the dark direction, keep its yellow border tokens yellow and its neutral
border tokens neutral at every level, and use the dark-family light select
chevron. Edit > Preferences > General > Theme SHALL list Dark, Light, Midnight,
Sand, and Business Class; choosing Business Class SHALL apply it immediately,
persist `themeFamily = 4`, restore across restarts, show the sun theme-toggle
icon, and invalidate icon caches so icons and custom-painted widgets follow.
The developer design-system browser SHALL offer Business Class as a family,
and `--dump-theme` SHALL include the Business Class family with every level.
The dark, light, midnight, and sand default-level values SHALL remain
unchanged.

#### Scenario: Business Class palette roles are consistent [ds_business_class_palette]

- **WHEN** the Business Class family is resolved at any brightness level
- **THEN** it exposes every role key the other families expose, its surfaces
  are neutral dark charcoal, its text and icons are lighter than its surfaces,
  its default-level workspace, chrome, menu bar, header, field, middle panel,
  color-panel footer, selection, selected layer row, and options bar match the
  reference palette, its `border`, `border-header`, `border-subtle`, and
  `border-options-bar` tokens are yellow/gold, its `border-column`,
  `border-tab`, and `border-disabled` tokens are neutral rather than yellow,
  its derived shades differ from their base tokens, and the other families'
  default-level values and new-token fallbacks are unchanged

#### Scenario: Business Class borders separate UI sections [ds_business_class_borders]

- **WHEN** the Business Class stylesheet is resolved at any brightness level
- **THEN** `QMenuBar` has a top rule using `border-header`, `QStatusBar` has a
  top rule using `border-subtle`, `QToolBar#optionsBar` uses
  `surface-options-bar` and a 1 px `border-options-bar` bottom edge, the
  workspace frame line uses the yellow `border` token, the panel column and
  tools column use the neutral `border-column` token, panel tabs use the
  neutral `border-tab` token, and disabled input rules use the neutral
  `border-disabled` token, with the yellow tokens staying yellow/gold and the
  neutral tokens staying neutral and distinct from their surfaces at that
  level

#### Scenario: Theme selector applies and persists Business Class [ds_business_class_selector]

- **WHEN** Edit > Preferences > General is opened and Business Class is chosen
  in the Theme selector, then the application restarts
- **THEN** the selector lists Dark, Light, Midnight, Sand, and Business Class,
  choosing Business Class applies its stylesheet immediately, `themeFamily`
  persists as `4`, and the restarted window restores Business Class with the
  sun theme icon and its icon colours

#### Scenario: Business Class supports the brightness levels [ds_business_class_levels]

- **WHEN** the brightness level changes while Business Class is active
- **THEN** Business Class remains the active family, its four levels are
  distinct, its yellow border tokens stay yellow/gold, its neutral border
  tokens stay neutral, and its stylesheet selects the dark-family light
  chevron asset

#### Scenario: Theme dump includes Business Class [ds_business_class_dump]

- **WHEN** the application is run with `--headless --dump-theme`
- **THEN** the JSON `families` array contains `dark`, `light`, `midnight`,
  `sand`, and `business-class`, each with all brightness levels and the same
  token keys

#### Scenario: Design-system browser previews Business Class [ds_business_class_browser]

- **WHEN** the design-system browser is opened and Business Class is selected
  in its Family control
- **THEN** the application switches to Business Class and the Foundations
  pages paint the Business Class token colours, and closing the browser
  restores the previous family
