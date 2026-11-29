## MODIFIED Requirements

### Requirement: Layer effects disclosure rows

The Layers panel SHALL list a styled layer's effects nested under its row: one
synthetic **Effects** group row at the layer's depth plus one, and one synthetic
child row per supported effect instance the layer currently carries at the layer's
depth plus two, in the Layer Style dialog's family and instance order (Bevel &
Emboss through Drop Shadow). A singleton SHALL use the effect's CS6 title;
instances in a repeated family SHALL use that title followed by their one-based
position, matching the dialog. Unsupported data SHALL retain the existing fallback. The layer row SHALL expose the group through its single
right-edge list toggle beside its `fx` badge: the toggle points down when the
combined list is closed and up when it is open, closing it SHALL hide every
synthetic group on the layer, and clicking the `fx` badge SHALL also toggle the
combined list. The **Effects** group row SHALL carry an eye that toggles the
layer's master effect switch (`fx.visible`) and SHALL NOT carry its own
disclosure; each effect row SHALL carry an eye that toggles that effect's
enabled state (`<effect>.on`, or the matching numbered instance key), while the
effect stays listed so it can be switched back on. Double-clicking an effect row
SHALL open that instance's editor. A repeated instance eye toggle SHALL use the
row's human-readable numbered title in its undo history label. Applied additions,
reordering and removals and saved-document reopening SHALL update the rows and
their enabled states. The Effect filter SHALL continue to match a layer by effect
family even when it carries repeated instances. The synthetic rows SHALL draw no `fx` thumbnail; each row's
group header's eye SHALL align with the owning layer's image-thumbnail right
edge and each child row SHALL sit one indent step deeper, and a hidden row SHALL
paint the eye-off glyph at 50% opacity
while keeping the eye slot clickable. Clicking a synthetic row outside its eye
SHALL select the owning layer. The layer's left eye cell and right cell SHALL
span the layer + list block, and no horizontal rule SHALL be drawn between the
nested rows or between the Effects and Smart Filters groups. A newly styled
layer SHALL start expanded when the panel option **Expand New Effects** is on,
and a layer with no effects SHALL show no group row. Each eye toggle SHALL be
one undoable history state. A synthetic effects row SHALL NOT be renamed,
dragged, dropped on, or made the document's layer target.

#### Scenario: A styled layer shows its effects nested [lpr_fx_rows]

- **WHEN** a pixel layer carries a drop shadow and is shown in the panel
- **THEN** its row is followed by a synthetic `Effects` group row and a `Drop
  Shadow` effect row at the next two depths

#### Scenario: The Effects eye toggles the master switch [lpr_fx_group_eye]

- **WHEN** the `Effects` group row's eye is clicked while the layer's effects are shown
- **THEN** `fx.visible` becomes false, the composite shows the layer unstyled,
  and the row's eye reads hidden

#### Scenario: An effect eye toggles that effect [lpr_fx_effect_eye]

- **WHEN** a `Drop Shadow` effect row's eye is clicked
- **THEN** `dropShadow.on` flips and the composite changes, while the effect row
  stays listed

#### Scenario: A new style starts expanded [lpr_fx_expand_new]

- **WHEN** a layer with no style gains one while **Expand New Effects** is on
- **THEN** the layer's `Effects` group and its effect rows are shown expanded

#### Scenario: An unstyled layer shows no group [lpr_fx_no_group]

- **WHEN** a layer that carries no layer style is shown
- **THEN** no `Effects` row follows it

#### Scenario: Repeated rows address the matching instance [layers-repeat-instance]

- **WHEN** a layer has two Color Overlays with distinct values and an ordinary Drop Shadow, and the user clicks the second overlay eye or double-clicks its row
- **THEN** both overlays are listed ahead of the Drop Shadow, only the second overlay changes enabled state, its undo history label uses its numbered title, and double-click opens the second overlay's editor

#### Scenario: Applied changes and reopening refresh the rows [layers-repeat-refresh]

- **WHEN** the user reorders repeated effects, saves and reopens the styled document, and removes an instance
- **THEN** the rows and eyes reflect the applied and reopened order, and the remaining singleton uses its usual title

#### Scenario: Effect filter matches a repeated family [layers-repeat-filter]

- **WHEN** the Effect filter selects Color Overlay for a layer with repeated overlays, including a disabled first instance
- **THEN** the layer remains visible under that family filter and a layer without that effect is hidden
