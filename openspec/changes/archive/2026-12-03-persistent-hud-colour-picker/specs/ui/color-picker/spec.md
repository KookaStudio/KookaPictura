## MODIFIED Requirements

### Requirement: Painting tools have a canvas colour picker

On a canvas with a painting tool active and no competing gesture, the application SHALL open a raster HUD at the pointer for Shift+Alt+right-press or, on macOS, Control+Option+Command+left-press. The invoking motion and release SHALL neither pick nor sample a colour and SHALL leave the HUD visible. An ordinary left click or drag starting in a colour control SHALL preview the selected colour and commit a changed foreground on left release while leaving the HUD open, without painting, panning or adding document history. The operation SHALL be available to both software and hardware-backed canvases.

A left click outside or a plain right click inside SHALL dismiss the HUD and consume that dismissal sequence. A plain right click outside SHALL dismiss the HUD and let that same click open the normal brush preset menu through native canvas routing.

#### Scenario: Opening does not pick or dismiss [hud_invocation]
- **WHEN** a painting tool invokes the HUD and moves or releases the invoking button over a colour control
- **THEN** the HUD remains visible, the foreground and candidate are unchanged, and the canvas receives no paint or context action

#### Scenario: The gesture commits the foreground and owns the mouse [hud_commit]
- **WHEN** the user makes successive left clicks or drags over the HUD colour controls after opening it
- **THEN** each changed pick commits foreground on left release with the HUD still open, and the canvas and history are untouched

#### Scenario: Dismissal routes the initiating click correctly [hud_dismissal]
- **WHEN** a visible HUD receives a left click outside, a plain right click inside, or a plain right click outside
- **THEN** it closes for all three gestures, and only the plain outside right click reaches the canvas context menu using its original click and position

#### Scenario: Non-painting input keeps its normal routing [hud_eligibility]
- **WHEN** a Move tool receives the HUD chord or a painting tool receives a right-click without all the modifiers
- **THEN** no HUD opens and the input keeps its normal canvas routing

#### Scenario: Native raster input preserves the gesture [hud_native]
- **WHEN** the picker is used in native Wayland and XCB windows, using the shortcut, dragging with the left button in both modes, and right-clicking outside
- **THEN** the shortcut releases without changing colour, left drags pick with the HUD still open and Space does not pan, and the outside right click opens the brush menu once

### Requirement: The HUD provides hue selection and temporary axis control

General Preferences SHALL provide a persistent Hue Strip or Hue Wheel selection, defaulting to Hue Strip. The strip changes hue vertically and the wheel changes hue by angle. Both provide saturation and value controls. The HUD SHALL have a compact top-right mode switch that leaves it open and preserves its current selection and foreground while switching modes. The chosen mode SHALL become the saved preference.

Holding Space during picking SHALL hold the most recently adjusted component, shade or hue, while permitting changes to the other component. During a left pick, re-pressing Alt/Option SHALL temporarily sample the canvas with the existing Eyedropper scope and sample size.

#### Scenario: The wheel setting is persisted and applied [hud_preference]
- **WHEN** General Preferences saves Hue Wheel and the preference is reopened before invoking the HUD
- **THEN** Hue Wheel remains selected and a left drag around the wheel changes the hue

#### Scenario: The top-right control switches usable modes [hud_mode_switch]
- **WHEN** the user chooses the other mode in the HUD, makes a left pick, then switches back and makes another pick
- **THEN** switching leaves foreground and focus intact, each layout updates foreground from its controls, and reopening uses the selected mode

#### Scenario: Space holds either colour component [hud_lock]
- **WHEN** Space is held after choosing a shade or hue during a left pick
- **THEN** moving over that control leaves it fixed, the other control can change, and releasing Space restores both controls

#### Scenario: Re-pressing Alt samples the image [hud_sample]
- **WHEN** an ordinary left pick is in progress, Alt/Option is pressed again and the pointer moves onto an image pixel
- **THEN** the candidate is the scoped Eyedropper colour and left release commits it while the HUD stays open

### Requirement: Cancelling the HUD leaves the foreground intact

Escape, focus or mouse-grab loss, replacement of the bound document, and a tool change SHALL dismiss the HUD and discard any pending colour change without reverting previously committed foreground picks or feeding a cancelled drag to a painting or navigation tool. A new press SHALL behave normally if a cancelled release never arrives.

#### Scenario: Cancelling a changed candidate leaves the foreground intact [hud_cancel]
- **WHEN** the user has committed one foreground pick, starts a new left drag and cancels with Escape, loses the gesture grab or changes tools
- **THEN** the HUD closes, the last committed foreground and document history stay unchanged, and the matching pointer release does no work

#### Scenario: Focus loss without a release does not block the next click [hud_missing_release]
- **WHEN** a HUD gesture loses focus without a button release and the next press happens on the refocused or newly bound canvas
- **THEN** the fresh press follows the ordinary routing
