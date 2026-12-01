## REMOVED Requirements

### Requirement: Layer style panel integration

**Reason**: It limited Blending Options to pixel, group, and type rows and kept
it out of the Background's menu (#1679). Its scenario "An adjustment row omits
the style rows" no longer holds, and a MODIFIED block cannot drop a scenario.

**Migration**: Replaced by "Layer style integration on every row", which keeps
every other rule and scenario and offers Blending Options on every
non-Background row and, disabled, on the Background.

## ADDED Requirements

### Requirement: Layer style integration on every row

The Layers panel SHALL be the surface that reaches the layer-style feature. A
row double-click outside the name, the eye/mask controls, and a fill or
adjustment layer's content thumbnail SHALL open the Layer Style dialog on
Blending Options for that layer when the layer can carry a style
(`layer_style_can_edit`), and SHALL do nothing otherwise. A double-click on an
adjustment layer's content thumbnail SHALL show the Properties panel; a
double-click on a fill layer's content thumbnail SHALL open its fill editor. The
row context menu SHALL offer **Blending Options…**, **Copy Layer Style**,
**Paste Layer Style**, and **Clear Layer Style** as implemented commands:
Blending Options SHALL appear on every non-Background row — pixel, group, type,
shape, Smart Object, adjustment, and fill — and SHALL be enabled only where the
layer can carry a style; Copy and Clear SHALL be enabled when the row's layer
carries a style; Paste SHALL be enabled when the app-wide style clipboard is
non-empty. Choosing a command SHALL act on the row's layer through the
layer-style bridge and SHALL record through the bridge's own history.

The Background's brief row menu SHALL offer **Blending Options…** disabled, with
a tooltip saying the Background is locked and must be converted to a layer
first. No Background entry point SHALL convert the Background without the Layer
from Background dialog, and none SHALL open a Layer Style dialog on the locked
Background. The Background's brief row menu SHALL NOT offer the style clipboard
rows.

An `Alt`-click on a row whose layer carries effects — its right-edge `fx`
region — SHALL toggle every layer's effects through
`layer_style_set_all_visible`, showing them when all were hidden and hiding
them when any were shown, as one undoable step. A row that carries no effect —
an adjustment or fill row in particular, or a layer whose effects are all gone
— has no `fx` region, so that `Alt`-click SHALL do nothing.

The filter row's **Effect** dimension SHALL be enabled and SHALL list the ten
effect keys from `layer_style_effect_names()`; selecting an effect SHALL match
the rows whose layer carries that effect (and, as with the other dimensions,
their ancestors), and a row whose layer does not carry it SHALL be filtered out.

#### Scenario: A double-click opens Blending Options

- **WHEN** a pixel layer row is double-clicked outside its name and its eye/mask controls
- **THEN** the Layer Style dialog opens on Blending Options for that layer

#### Scenario: A background double-click does not open a style [lpr_blend_background_padding]

- **WHEN** the Background row is double-clicked outside its name and the Layer from Background dialog is cancelled
- **THEN** no Layer Style dialog opens and the Background stays a locked Background

#### Scenario: The style rows report their enablement

- **WHEN** the row menu is opened for a pixel layer that carries a color overlay and has a copied style available
- **THEN** Blending Options, Copy Layer Style, Paste Layer Style, and Clear Layer Style are all enabled

#### Scenario: An unstyled pixel row disables Copy and Clear

- **WHEN** the row menu is opened for a pixel layer with no layer style
- **THEN** Blending Options is enabled and Copy Layer Style, Paste Layer Style, and Clear Layer Style are disabled

#### Scenario: Every layer row offers Blending Options [lpr_blend_every_row]

- **WHEN** the row menu is opened for a pixel, group, type, shape, Smart Object, adjustment, or fill row
- **THEN** each offers an enabled Blending Options… along with Copy Layer Style, Paste Layer Style, and Clear Layer Style

#### Scenario: An adjustment row's menu opens Blending Options [lpr_blend_adjustment_menu]

- **WHEN** Blending Options… is chosen from a Levels adjustment row's menu
- **THEN** the Layer Style dialog opens on Blending Options for that adjustment layer

#### Scenario: An adjustment row's padding opens Blending Options [lpr_blend_adjustment_padding]

- **WHEN** an adjustment or fill row is double-clicked to the right of its name, outside its controls and badges
- **THEN** no inline editor opens and the Layer Style dialog opens on Blending Options for that layer

#### Scenario: The Background's Blending Options is disabled [lpr_blend_background_menu]

- **WHEN** the row menu is opened for the Background
- **THEN** it offers Blending Options… disabled, hovering it shows a tooltip saying the Background is locked, and choosing it leaves the Background unconverted

#### Scenario: The row menu clears a row's style

- **WHEN** Clear Layer Style is chosen for a pixel row that carries a style
- **THEN** the row's style is removed in one undoable step and its fx badge disappears

#### Scenario: Alt-clicking the fx region toggles all effects

- **WHEN** the user `Alt`-clicks the fx badge of a styled row while effects are shown
- **THEN** every layer's effects are hidden in one undoable step, and a second `Alt`-click shows them again

#### Scenario: The Effect dimension matches styled rows

- **WHEN** the filter uses the Effect dimension with an effect a layer carries
- **THEN** that layer's row is shown and rows without the effect are hidden

#### Scenario: The Effect dimension lists the effect keys

- **WHEN** the filter's Effect dimension is selected
- **THEN** its choices are the ten effect keys from the layer-style effect list

#### Scenario: An adjustment content thumbnail opens Properties [lpr_adjustment_thumb_opens]

- **WHEN** the user double-clicks an adjustment layer's content thumbnail
- **THEN** the Properties panel is shown on that adjustment and no Layer Style dialog opens

#### Scenario: A fill content thumbnail opens the fill editor [lpr_fill_thumb_opens]

- **WHEN** the user double-clicks a fill layer's content thumbnail
- **THEN** the matching fill editor opens and no Layer Style dialog opens
