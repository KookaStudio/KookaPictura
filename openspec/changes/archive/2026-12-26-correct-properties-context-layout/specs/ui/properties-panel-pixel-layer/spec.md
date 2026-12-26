## MODIFIED Requirements

### Requirement: Compact section layout

The Transform section SHALL place W over H and X over Y beside them, with value
boxes aligned within each column. A third row SHALL place the angle picker beside
its unlabelled field with horizontal and vertical flips to their right. Align and
Distribute SHALL show Align first and expose Distribute and Align To below it on
expansion. Document Canvas SHALL place X and Y beside W and H with Mode and depth
stacked below. Each section SHALL open with a full-width header band.

#### Scenario: Groups share rows [ppl_layout_rows]

- **WHEN** the pixel-layer and document pages are shown in turn
- **THEN** size and position share two rows, rotation and flips share a third row on Pixel Layer, distribution expands below alignment and Document stacks Mode above depth

#### Scenario: Value boxes hug their labels [ppl_layout_hug]

- **WHEN** the pixel-layer page is shown wider than its fields need
- **THEN** the W and X fields keep their natural width
