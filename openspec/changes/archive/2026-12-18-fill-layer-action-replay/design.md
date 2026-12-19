## Design

`createFillLayerFromDialog` takes an optional `FillLayerCreation` out-parameter
filled after a successful creation with the kind, content payload, name, color
label, blend mode, opacity, and clipping. The Layer menu fill handlers
(`LayerNewFillSolidColor`, `LayerNewFillGradient`, `LayerNewFillPattern`) record
those values through `CommandRegistry::recordCommand`; the command-bus fallback
sees the explicit report and does not append a second step.

Each of the three commands registers a replay executor that calls
`add_fill_layer` with the recorded values, anchored at the active layer. When a
persisted step carries empty parameters (recorded before this change), the
executor supplies a sensible default: the current foreground color for Solid
Color, the default black-to-white linear gradient for Gradient, and the first
available pattern for Pattern. Refusals name the reason and leave the document
unchanged.
