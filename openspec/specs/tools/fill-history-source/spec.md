# tools/fill-history-source Specification

## Purpose
Lets Edit > Fill and Fill Path fill from the History Brush's source state.

## Requirements

### Requirement: History fill source

Edit > Fill's and Fill Path's Contents SHALL offer History, which SHALL fill
the target with the active layer's pixels from the History Brush's source
state (by default the opening state), through the chosen Mode and Opacity.
History SHALL be refused for a layer mask target and when the source no longer
holds the layer. Transparent source pixels lay no paint, as with any fill
colour; this approximates CS6, which restores them.

#### Scenario: Edit > Fill restores from History [fill_history_edit]

- **WHEN** a white layer is painted black, then Edit > Fill fills it with History at 100 %
- **THEN** the layer is white again, and the newest history state is "Fill"

#### Scenario: Fill Path restores from History inside the path [fill_history_path]

- **WHEN** a white layer is filled black, then Fill Path fills a square path with History
- **THEN** the square is white again, and the outside stays black
