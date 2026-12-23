## ADDED Requirements

### Requirement: The shape outline follows Free Transform's preview

During a shape layer's Free Transform scale preview, the displayed target path and any visible anchors and direction handles SHALL follow the transformed shape. Previewing SHALL preserve the committed path and history. Cancel SHALL restore the original display.

#### Scenario: A released scale drag keeps the shape overlay aligned [slt_overlay_preview]

- **WHEN** a user scales a shape layer with Ctrl+T and releases the drag before applying
- **THEN** the visible outline and editing points SHALL match the scaled preview while the stored shape and history stay at their original state
- **AND** cancel SHALL restore the original overlay, applying the transform SHALL commit the displayed geometry as a single history state, and undo SHALL restore the original geometry and overlay
