# Spec Delta

## ADDED Requirements

### Requirement: Midnight options bar accent

The Midnight theme SHALL paint the top tool-options banner (`QToolBar#optionsBar`)
with a dark-blue surface darker than the Midnight panel surface and a hot-pink
bottom edge, using the `surface-options-bar` and `border-options-bar` tokens.
The options bar SHALL take those two colours from the stylesheet tokens rather
than literals, and its brightness levels SHALL shift both tokens with the rest
of the palette while keeping the hot-pink edge distinct. Dark and Light SHALL
keep their existing options-bar surface and border colours unchanged.

#### Scenario: Midnight options bar surface and edge [ds_midnight_options_bar]

- **WHEN** the Midnight family is applied at its default brightness level
- **THEN** `surface-options-bar` is a dark blue darker than the Midnight
  `surface` token, `border-options-bar` is hot pink, the
  `QToolBar#optionsBar` rule uses both tokens with a 1 px bottom border, and the
  Dark and Light options-bar tokens match their existing surface and border
  values

#### Scenario: Options bar follows Midnight brightness levels [ds_midnight_options_bar_levels]

- **WHEN** the brightness level changes while Midnight is active
- **THEN** `surface-options-bar` and `border-options-bar` shift with the level,
  remain distinct from each other and from the panel surface, and the regenerated
  stylesheet substitutes the new values in the `QToolBar#optionsBar` rule
