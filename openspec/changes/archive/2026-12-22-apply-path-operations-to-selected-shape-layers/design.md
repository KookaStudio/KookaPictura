## Decisions

Keep Work Path, saved path, vector-mask and focused component operations on
their existing route. With none of those targets, apply the operation to the
entire layer selection. Subtract removes all front operands from the backmost
selected shape. The topmost selected layer supplies the result's style and
position. Normalize each operand under its own fill rule and reuse the bounded
Rust polygon overlay. Preserve unrelated layers.

Admit visible editable shape peers with compatible masks. A mixed,
cross-container, clipped or protected selection disables the layer operation.
Refuse masks whose unsupported modifiers or geometry would change the result.
Stage deletion and replacement together before publishing to history.

## References

[Adobe path editing](https://helpx.adobe.com/photoshop/desktop/draw-shapes-paths/create-shapes/manage-path-components.html)
describes the within-path operation.
[CS6-era walkthrough](https://www.sitepoint.com/create-a-travel-agency-advertisement-in-photoshop/)
shows the corresponding selected-layer subtraction.
[Shape-layer attributes](https://www.henke.design/post/cut-shapes-in-photoshop)
describes the topmost style inheritance.
