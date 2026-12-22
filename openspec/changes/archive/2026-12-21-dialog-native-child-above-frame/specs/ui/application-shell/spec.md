## MODIFIED Requirements

### Requirement: A click on a blocked frame surfaces its dialog

While a dialog run through the shell's dialog runner blocks the frame's input,
a mouse press on the frame SHALL bring that dialog forward and activate it,
as a modal dialog would. Input the runner allows through to the frame's canvas
— eyedropper sampling, refinement brush strokes, and canvas navigation —
SHALL keep the dialog forward and active as well. On macOS the runner SHALL
attach the dialog as a normal-level native child window above the parent frame
so activating the parent cannot reorder the dialog behind it. The Preset
Manager SHALL re-activate itself when its open or save file dialog closes.

#### Scenario: A blocked click brings the dialog back [blocked_click_raises_dialog]

- **WHEN** the Preset Manager is open, the frame takes activation, and the user clicks the frame
- **THEN** the Preset Manager becomes the active window again

#### Scenario: Canvas sampling keeps the dialog above the frame [canvas_sampling_keeps_dialog_above]

- **WHEN** the Color Picker is open, the frame takes activation, and the user clicks the canvas with the eyedropper sampler armed
- **THEN** the canvas sample reaches the picker and the picker becomes the active window again

#### Scenario: The dialog is a native child above the frame [dialog_native_child_above_frame]

- **WHEN** a dialog runs through the shell's dialog runner on macOS with a parent frame
- **THEN** the dialog is a normal-level native child window of the parent frame
