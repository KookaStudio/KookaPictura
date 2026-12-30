# Spec Delta

## MODIFIED Requirements

### Requirement: The engine owns one adjustment catalogue

The engine SHALL publish one catalogue of adjustment and fill-layer kinds in CS6
menu order. Each entry SHALL carry:

- its kind id, as a typed engine value that every adjustment-or-fill decision in
  the workspace is written against;
- its CS6 title;
- its Image-menu command: a dialog under Image > Adjustments, a direct command
  under Image > Adjustments, a direct command at the Image menu root, or none;
- whether Layer > New Adjustment Layer (or New Fill Layer) offers it, and whether
  that leaf carries an ellipsis;
- its Adjustments panel tile icon id, if it has a tile;
- its Adjustments panel menu label, if it has a menu row;
- whether the GPU compositor can apply it, and by which route;
- its dialog-default and new-layer-default block builders, when applicable;
- its direct-adjustment constructor, when applicable.

The typed kind enum and its `ALL` list SHALL be generated from one declaration.
The engine SHALL expose the dialog block, new-layer block, and direct adjustment
through their catalogue row. Automated coverage SHALL compare the complete
catalogue with generated `ALL` in both directions.

The catalogue SHALL cover:

- the seventeen dialog adjustments: the sixteen CS6 dialogs in CS6 order,
  then the Light adjustment;
- the layer-only Clarity and Dehaze adjustment;
- the six direct commands: Invert, Desaturate and Equalize under Image >
  Adjustments plus Auto Tone, Auto Contrast and Auto Color at the Image root;
- the three fill layers, Solid Color, Gradient and Pattern.

Shadows/Highlights SHALL be a dialog only, with no adjustment-layer entry. Invert
SHALL be both a direct command and an adjustment layer without an ellipsis. Every
Image-menu and layer-menu entry SHALL name a command that exists in the command
catalogue.

Each catalogued adjustment kind SHALL have exactly one typed kind value, and the
catalogue SHALL contain exactly one entry for it. A kind that carries an
adjustment layer SHALL have the same typed kind value whether the block came from
a dialog default or from a new layer.

HDR Toning, Match Color and Replace Color are image commands with their own
dialogs and no adjustment layer. They SHALL stay outside the catalogue.

#### Scenario: Catalogue covers every kind once [adjust_catalogue_complete]

- **WHEN** the catalogue is enumerated
- **THEN** every kind id appears exactly once. The dialog entries are the seventeen
  Image > Adjustments dialogs: the sixteen in CS6 order, with Color Lookup after
  Channel Mixer, then Light.
  Each dialog kind has a default adjustment block.

#### Scenario: Layer entries exclude Shadows/Highlights [adjust_catalogue_layer_rows]

- **WHEN** the New Adjustment Layer entries are listed in catalogue order
- **THEN** they are the sixteen CS6 layer adjustments with Color Lookup and Invert
  and without Shadows/Highlights, then Light and Clarity and Dehaze, for eighteen entries, and only Invert lacks an ellipsis

#### Scenario: Catalogue entries resolve to commands [adjust_catalogue_commands]

- **WHEN** each entry's Image-menu path and layer-menu path is looked up in the
  command catalogue
- **THEN** every path resolves to a command id. The Auto entries resolve at the
  Image root.
