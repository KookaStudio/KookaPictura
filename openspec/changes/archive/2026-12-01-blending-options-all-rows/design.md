# Design

The row-action table already routes **Blending Options…** to the
`LayerStyleBlendingOptions` registry command, whose enabled provider is
`layer_style_can_edit` on the row anchor. That check already accepts every
layer but the Background, and the padding double-click already calls
`openLayerStyle` for any kind outside the content thumbnail. So the change is
the table's kind mask: `Adjustment` joins `Pixel | Group | Type` (shape and
Smart Object rows resolve as pixel rows; fill rows report the `adjustment`
kind).

The Background's brief menu adds the same registry action first, forced
disabled, with a "Background is locked" tooltip, followed by a separator so it
reads as the regular menu's first block. The registry command's own provider
would refuse it anyway; forcing it keeps the entry inert even if the provider
changes.
