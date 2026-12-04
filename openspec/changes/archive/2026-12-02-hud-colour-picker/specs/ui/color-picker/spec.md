# Spec Delta

## ADDED Requirements

### Requirement: Painting tools have a canvas colour picker

On a canvas with a painting tool active and no competing gesture, the
application SHALL open a raster HUD at the pointer for Shift+Alt+right-press
or, on macOS, Control+Option+Command+left-press. It SHALL retain the HUD after
the invocation modifiers are released. While the button is held, the
application SHALL show the candidate colour in the HUD. Releasing the
invoking button SHALL dismiss the HUD and set the foreground colour,
without painting, opening a context menu, or adding document history.
The operation SHALL be available to both software and hardware-backed
canvases.

#### Scenario: The gesture commits the foreground and owns the mouse [hud_commit]
- **WHEN** a painting tool invokes the HUD, releases the modifiers, drags across the shade and hue controls, and releases the invoking button
- **THEN** the HUD is dismissed, the selected colour becomes the foreground, and the canvas and history are untouched

#### Scenario: Non-painting input keeps its normal routing [hud_eligibility]
- **WHEN** a Move tool receives the HUD chord or a painting tool receives a right-click without all the modifiers
- **THEN** no HUD opens and the input keeps its normal canvas routing

#### Scenario: Native raster input preserves the gesture [hud_native]
- **WHEN** the picker is used in native Wayland and XCB windows, including dragging outside the HUD and releasing
- **THEN** the foreground follows the candidate on release, Space does not pan, and no context menu takes the drag

### Requirement: The HUD provides hue selection and temporary axis control

General Preferences SHALL provide a persistent Hue Strip or Hue Wheel
selection, defaulting to Hue Strip. The strip changes hue vertically and the
wheel changes hue by angle. Both provide saturation and value controls.
Holding Space during picking SHALL hold the most recently adjusted
component, shade or hue, while permitting changes to the other component.
Pressing Alt/Option again SHALL temporarily sample the canvas with the
existing Eyedropper scope and sample size.

#### Scenario: The wheel setting is persisted and applied [hud_preference]
- **WHEN** General Preferences saves Hue Wheel and the preference is reopened before invoking the HUD
- **THEN** Hue Wheel remains selected and dragging around the wheel changes the hue

#### Scenario: Space holds either colour component [hud_lock]
- **WHEN** Space is held after choosing a shade or hue
- **THEN** moving over that control leaves it fixed, the other control can change, and releasing Space restores both controls

#### Scenario: Re-pressing Alt samples the image [hud_sample]
- **WHEN** the invoke modifiers are released, Alt/Option is pressed again and the pointer moves onto an image pixel
- **THEN** the candidate is the scoped Eyedropper colour and releasing the pointer commits it

### Requirement: Cancelling the HUD leaves the foreground intact

Escape, focus or mouse-grab loss, replacement of the bound document, and a
tool change SHALL dismiss the HUD without committing its candidate or
feeding the cancelled drag to a painting or navigation tool. A new press
SHALL behave normally if the cancelled release never arrives.

#### Scenario: Cancelling a changed candidate leaves the foreground intact [hud_cancel]
- **WHEN** the user drags to a new candidate and cancels with Escape, loses the gesture grab or changes tools
- **THEN** the HUD closes, the foreground and history stay unchanged, and the matching pointer release does no work

#### Scenario: Focus loss without a release does not block the next click [hud_missing_release]
- **WHEN** a HUD gesture loses focus without a button release and the next press happens on the refocused or newly bound canvas
- **THEN** the fresh press follows the ordinary routing
