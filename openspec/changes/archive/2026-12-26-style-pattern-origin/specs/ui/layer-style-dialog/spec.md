## ADDED Requirements

### Requirement: Position and reset style patterns

The dialog SHALL allow canvas dragging and Snap To Origin on Pattern Overlay and enabled Bevel Texture. Reset SHALL clear both offsets relative to the existing linked layer or unlinked document anchor and preserve other style settings.

#### Scenario: Reset a moved overlay [overlay-origin]
- **WHEN** the user drags a Pattern Overlay then clicks Snap To Origin
- **THEN** the overlay returns to its anchor with its scale and link unchanged

#### Scenario: Reset bevel relief [texture-origin]
- **WHEN** the user enables Texture, moves the pattern and clicks Snap To Origin
- **THEN** the relief returns to its anchor without changing its depth or link and Cancel restores the prior offset
