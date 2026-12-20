## ADDED Requirements

### Requirement: Swatch application honors content locks

Swatch application SHALL update editable Type and Shape color metadata when the layer has its intrinsic pixel lock. It SHALL preserve a fully locked layer's color.

#### Scenario: Swatch colors remain editable with intrinsic pixel locks [sw_cc_intrinsic_locks]
- **WHEN** a color is clicked while live Type or Shape with its intrinsic pixel lock is selected
- **THEN** the selected layer's color changes

#### Scenario: Swatches respect Lock All [sw_cc_lock_all]
- **WHEN** a color is clicked while live Type with Lock All is selected
- **THEN** the foreground changes and the locked layer's color remains unchanged
