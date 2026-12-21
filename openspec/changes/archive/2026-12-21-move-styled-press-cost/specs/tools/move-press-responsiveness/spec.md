## MODIFIED Requirements

### Requirement: A Move press on the CPU stays within 50 ms

With GPU compute off, on a 4000×4000 RGB document with canvas-sized layers whose
visible layers reduce faithfully, a Move press on one plain layer or a move group
at fit and at 100 %, and on a styled layer at fit and at 100 %, SHALL build its
preview within 50 ms on the reference machine, and a release SHALL return to the
event loop within 50 ms. A press at a reduced level in a document holding a
layer a reduction would misdraw (#1933) and any composite of a canvas-sized
styled layer (#1932) MAY exceed it.

#### Scenario: Press and release are timed on the CPU [mvp_cpu_budget]

- **WHEN** `move_gesture_profile` runs at `PICTURA_PROFILE_SIDE=4000` in a release
  build, and on a real display a 4000×4000 document is dragged with GPU compute
  off
- **THEN** the one-layer, group, styled-at-fit and styled-at-100% presses and the
  release report 50 ms or less, and those drags start and end without a visible
  stall
