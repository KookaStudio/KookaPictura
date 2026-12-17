## ADDED Requirements

### Requirement: Resizable Curves dialog graph

The destructive Curves dialog's graph SHALL fill the width and height the
dialog leaves free as it is resized, and the plot SHALL stretch to the graph's
full rectangle. The graph SHALL keep its previous fixed size as its minimum.

#### Scenario: Grow the Curves dialog [CURVE-DIALOG-RESIZE]

- **WHEN** a user enlarges the Curves dialog by 200 px horizontally and 120 px vertically and clicks the plot three quarters across and halfway up
- **THEN** the graph grows by the same amounts and the new point lands at input 191 and output 128
