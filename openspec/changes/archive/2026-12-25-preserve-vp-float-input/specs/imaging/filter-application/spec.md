## ADDED Requirements

### Requirement: Vanishing Point preserves input across staged float edits

The workspace SHALL finish existing gestures before transferring editor ownership and process subsequent gestures separately in order.

#### Scenario: Shortcut during a drag [vp_float_shortcut]
- **WHEN** a float edit shortcut interrupts a drag or pan
- **THEN** the prior gesture ends before the worker starts and later hover cannot resume it

#### Scenario: Consecutive strokes [vp_float_strokes]
- **WHEN** a Brush or Stamp stroke drops a float and its preview is pending
- **THEN** subsequent strokes remain available while only pixels are changing

#### Scenario: Follow-up press [vp_float_follow_up]
- **WHEN** another left press or Marquee double-click follows a released gesture during float processing
- **THEN** the workspace handles the new gesture separately in order, including whole-plane selection on double-click

#### Scenario: Unchanged float preview [vp_float_noop]
- **WHEN** an Alt press on a float outside the layer changes no pixels while a preview is running
- **THEN** the current preview can still publish and unblock plane input
