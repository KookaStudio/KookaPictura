## Context

The [CS6 reference](https://help.adobe.com/archive/en/photoshop/cs6/photoshop_reference.pdf#page=445) describes Path Operations on selected existing components. Adobe also documents showing target paths and selecting across layers in its [path-editing guide](https://helpx.adobe.com/photoshop/using/editing-paths.html).

## Decisions

- Display other selected visible shape outlines as passive curves. Keep anchors, handles, and transform state attached to the focused path. Work and saved Paths rows take priority.
- Resolve the selected closed components against the other closed contours in the focused path. When all closed components are selected, the backmost contour supplies the base. Use the existing polygon overlay engine and preserve open components.
- Commit a changed outline in one history operation. The result is a constructive Boolean approximation, consistent with the drawing tools' current Boolean implementation. Undo restores the previous editable curves. New Layer keeps its drawing-default meaning. Merge Shape Components remains its own fill-preserving command.
