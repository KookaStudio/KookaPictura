# ui/color-picker Specification

## Purpose
The Color picker dialog: choose a colour by HSB, RGB, Lab, or hexadecimal.

## Requirements

### Requirement: Color picker dialog

The application SHALL provide a full Photoshop-style `ColorPickerDialog`: a
colour field whose plane and vertical ramp follow the selected axis (Hue,
Saturation, Brightness, Red, Green, or Blue), a new/current comparison swatch
whose lower half restores the colour the dialog opened with, and editable HSB,
RGB, Lab, CMYK, and hex fields. The CMYK fields SHALL be a projection of the
current colour through the application's working CMYK profile, and editing a CMYK
field SHALL convert through that profile back to the authoritative RGB colour. A
"Only Web Colors" option SHALL snap the colour to the 216-colour web-safe
palette. When the colour is not web-safe and Only Web Colors is off, a web-safe
alert SHALL be shown and clicking it SHALL select the nearest web-safe colour.
When the colour lies outside the working CMYK gamut, an out-of-gamut alert SHALL
be shown with a swatch of the closest printable CMYK equivalent, and clicking it
SHALL replace the colour with that equivalent. The dialog SHALL expose a modal
`getColor` helper returning an invalid colour on cancel.

#### Scenario: Picking a colour

- **WHEN** the Count options bar opens the picker on a group colour and a new colour is chosen and accepted
- **THEN** the dialog returns it and the group's marks redraw in it

#### Scenario: Web-safe snapping

- **WHEN** Only Web Colors is on
- **THEN** the chosen colour is snapped to the nearest multiple of 0x33 per channel

#### Scenario: The web-safe alert appears and snaps

- **WHEN** the current colour is not web-safe and Only Web Colors is off
- **THEN** the web-safe alert is visible and clicking it replaces the colour with the nearest multiple of 0x33 per channel

#### Scenario: The gamut alert applies the closest CMYK colour

- **WHEN** the current colour is outside the working CMYK gamut
- **THEN** the gamut alert is visible and clicking it replaces the colour with the closest printable CMYK equivalent

#### Scenario: CMYK fields are editable through the working profile

- **WHEN** the CMYK fields are set to a printable ink percentage
- **THEN** every readout updates from the profile conversion and the resulting colour is without a gamut alert

#### Scenario: An in-gamut colour hides the alerts

- **WHEN** the current colour is web-safe and inside the working CMYK gamut
- **THEN** both alerts are hidden

### Requirement: Picker entry points

The toolbox's foreground and background swatches SHALL open the color picker
dialog for that colour, and the Color panel SHALL embed the picker's colour
field and hue ramp inline so clicking them sets the active swatch.

#### Scenario: Toolbox swatch

- **WHEN** a toolbox foreground/background swatch is clicked and a colour chosen
- **THEN** that swatch adopts the chosen colour

#### Scenario: Color panel field

- **WHEN** the Color panel's field or ramp is clicked
- **THEN** the active foreground/background colour follows it

### Requirement: Hex shorthand and prefixes

The color picker's hexadecimal field SHALL accept a leading `#` or `0x`
(case-insensitive) and a three-digit shorthand, expanding each shorthand digit
to a pair (`#123` becomes `#112233`). A complete six-digit value SHALL apply
while the user types. A three-digit shorthand SHALL apply when the field is
committed by Enter or focus loss. A value that is neither three nor six hex
digits SHALL leave the current colour unchanged; committing an invalid value
SHALL restore the field to the current colour. After a commit the field SHALL
show the canonical bare uppercase six-digit value.

#### Scenario: Prefixes are accepted [cp_hex_prefix]

- **WHEN** `#aabbcc` or `0xAABBCC` is entered in the hex field
- **THEN** the picker's colour is `#aabbcc`

#### Scenario: Shorthand expands on commit [cp_hex_shorthand]

- **WHEN** `#123` is entered and the field is committed
- **THEN** the picker's colour is `#112233` and the field shows `112233`

#### Scenario: Invalid input leaves the colour [cp_hex_invalid]

- **WHEN** a value that is not three or six hex digits is committed
- **THEN** the picker's colour is unchanged and the field shows the current colour's hex

### Requirement: Add to Swatches

The color picker SHALL provide an Add to Swatches action that appends the
picker's current colour to the application's Swatches panel. The action SHALL
prompt for a name defaulting to the panel's next generated swatch name, and
SHALL append the colour only when the prompt is confirmed. The action SHALL NOT
close the picker. When the picker has no Swatches panel, the action SHALL be
disabled.

#### Scenario: Add the current colour [cp_add_swatch]

- **WHEN** Add to Swatches is clicked with a Swatches panel present and the name prompt is confirmed
- **THEN** the current colour is appended to the panel under the entered name and the picker stays open

#### Scenario: Cancel the name prompt [cp_add_swatch_cancel]

- **WHEN** the name prompt is cancelled
- **THEN** no swatch is appended

#### Scenario: No panel [cp_add_swatch_disabled]

- **WHEN** the picker has no Swatches panel
- **THEN** Add to Swatches is disabled

### Requirement: The color picker follows the picker preference

The application SHALL persist a Color Picker preference with `Adobe` and `System` choices, defaulting to `Adobe`. Every production picker entry point SHALL honour the preference through the shared `getColor` helper: `Adobe` SHALL open the application picker, and `System` SHALL open the platform/Qt colour dialog. A direct test construction of `ColorPickerDialog` MAY bypass the preference. The preference SHALL NOT affect the colour value returned or create a history state.

#### Scenario: The default is the Adobe picker

- **WHEN** the application starts with no stored picker preference
- **THEN** the reported preference is Adobe

#### Scenario: A stored preference survives a restart

- **WHEN** the preference is set to System and the session is saved and reloaded
- **THEN** the reported preference is System

#### Scenario: A chosen colour is returned by either picker

- **WHEN** a colour is accepted through the System picker
- **THEN** the caller receives the same RGB colour value it selected and no history state is added

### Requirement: The colour field's pointer is a circle

The Color Picker's colour field SHALL show a circular pointer while the pointer
is over it, matching the ring the field paints at the current colour, rather
than the platform crosshair. The field SHALL fall back to the crosshair when
the cursor asset cannot be loaded.

#### Scenario: The field pointer is a ring [cp_field_cursor]

- **WHEN** a `ColorPickerDialog` or the Color panel builds its colour field
- **THEN** the field's cursor is the circular asset, not the crosshair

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
