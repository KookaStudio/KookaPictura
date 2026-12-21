## ADDED Requirements

### Requirement: A styled layer's Move preview carries its effects

A styled pixel layer's live Move preview SHALL include the layer's effects
around its content, so an outside stroke or shadow is visible while dragging and
lands at the drop.

#### Scenario: A styled layer previews its effects [lct_move_preview_effects]
- **WHEN** a pixel layer with an enabled layer-effect stroke is dragged with the Move tool
- **THEN** the live moving image includes the stroke outside the content and lands with it
