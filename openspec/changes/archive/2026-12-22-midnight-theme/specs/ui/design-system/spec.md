# Spec Delta

## ADDED Requirements

### Requirement: Midnight theme family

The theme SHALL provide a Midnight family in addition to the dark and light
families. Midnight SHALL use the same token keys and four brightness levels as
the other families, with deep-blue dark surfaces, light text and icons, and
derived shades that stay distinct from their base tokens. Its default-level
palette SHALL use the reference palette: workspace `#0f2033`, panel surface
`#173a61`, header/recessed `#142f4c`, list field `#173355`, and selection
`#245892`. The dark and light default-level values SHALL remain unchanged.
Edit > Preferences > General > Theme SHALL list Dark, Light, and Midnight;
choosing Midnight SHALL apply it immediately, persist it across restarts, and
invalidate the icon caches so icons and custom-painted widgets follow. The
developer design-system browser SHALL offer Midnight as a family, and
`--dump-theme` SHALL include the Midnight family with every level. Midnight
SHALL derive its brightness levels in the same direction as the dark family
and SHALL use the dark-family select chevron.

#### Scenario: Dark and Light keep their chrome [ds_classic_chrome]

- **WHEN** the Dark or Light stylesheet is resolved at any brightness level
- **THEN** the menu bar and status bar have no top rule, the Color panel footer
  uses the panel surface with fields on the input surface, and a selected layer
  row derives from the list's own palette

#### Scenario: Midnight palette roles are consistent [ds_midnight_palette]

- **WHEN** the Midnight family is resolved at any brightness level
- **THEN** it exposes every role key the dark and light families expose, its
  surfaces are blue-tinted and darker than its light text and icons, its
  default-level workspace, panel, header, field, and selection match the
  reference palette, its derived shades differ from their base tokens, and the
  dark and light default-level values are unchanged

#### Scenario: Theme selector applies and persists Midnight [ds_midnight_selector]

- **WHEN** Edit > Preferences > General is opened and Midnight is chosen in the
  Theme selector, then the application restarts
- **THEN** the selector lists Dark, Light, and Midnight, choosing Midnight
  applies its stylesheet immediately, `themeFamily` persists as `2`, and the
  restarted window restores Midnight with icons and custom-painted widgets
  using its colours

#### Scenario: Midnight supports the brightness levels [ds_midnight_levels]

- **WHEN** the brightness level changes while Midnight is active
- **THEN** Midnight remains the active family, its four levels are distinct,
  and its stylesheet still selects the dark-family chevron asset

#### Scenario: Theme dump includes Midnight [ds_midnight_dump]

- **WHEN** the application is run with `--headless --dump-theme`
- **THEN** the JSON `families` array contains `dark`, `light`, and `midnight`,
  each with all brightness levels and the same token keys

#### Scenario: Design-system browser previews Midnight [ds_midnight_browser]

- **WHEN** the design-system browser is opened and Midnight is selected in its
  Family control
- **THEN** the application switches to Midnight and the Foundations pages paint
  the Midnight token colours, and closing the browser restores the previous
  family
