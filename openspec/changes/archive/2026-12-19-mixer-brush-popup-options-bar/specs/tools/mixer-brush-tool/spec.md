## ADDED Requirements

### Requirement: Mixer Brush brush popup

With the Mixer Brush active, a canvas right-click SHALL open the shared Brush Preset picker as a compact popup without the preset grid. The popup SHALL show the brush preview, Size (1–5000 px) and Hardness (0–100 %) number boxes and sliders, Spacing (1–1000 %), Angle (-180–180°), Roundness (0–100 %), and a Size Control menu (Off / Pen Pressure / Stylus Wheel). Editing any control SHALL update the shared brush immediately. The popup SHALL dismiss on Escape and on an outside pointer press without consuming that press.

#### Scenario: Mixer right-click opens the compact brush popup [mx_popup_open]
- **WHEN** the Mixer Brush is active and the user right-clicks the canvas
- **THEN** the compact Brush Preset popup opens at the pointer with the preview, Size, Hardness, Spacing, Angle, Roundness, and Size Control visible and the preset grid hidden

#### Scenario: Popup edits the live brush [mx_popup_edit]
- **WHEN** Size, Hardness, Spacing, Angle, or Roundness is changed in the Mixer popup
- **THEN** the shared brush options change immediately and the controls reflect later external changes

#### Scenario: Size pressure warns when no tablet is available [mx_popup_pressure]
- **WHEN** Pen Pressure or Stylus Wheel is selected as the Size Control and the controller reports no tablet pressure
- **THEN** the popup shows a warning icon and sets the matching brush dynamics, hiding the warning when tablet pressure is available or Size Control returns to Off

#### Scenario: Mixer popup dismisses without stealing the press [mx_popup_dismiss]
- **WHEN** the Mixer popup is open and Escape is pressed or the pointer is pressed outside it
- **THEN** the popup closes and an outside press still reaches the canvas

### Requirement: Mixer Brush options bar layout

The Mixer Brush options bar SHALL present its controls in CS6 order: tool picker, brush tip picker, brush settings button, current brush load swatch, automatic Load and Clean toggles, preset combo, Wet, Load, Mix, Flow, more-load-options button, brush panel settings button, Angle, Roundness, Sample All Layers checkbox, and the target icon. The Wet, Load, Mix, Flow, Angle, Roundness, automatic Load/Clean, preset, Sample All Layers, and target controls SHALL keep their option bindings and sync.

#### Scenario: Mixer options bar order [mx_bar_order]
- **WHEN** the Mixer Brush page is built
- **THEN** its controls appear in the specified left-to-right order with a Custom preset entry

#### Scenario: Mixer options bar bindings [mx_bar_bindings]
- **WHEN** the Mixer options bar controls are edited or their buttons are clicked
- **THEN** Wet, Load, Mix, Flow, Angle, Roundness, automatic Load/Clean, Sample All Layers, the panel toggle, and the shared brush popup respond
