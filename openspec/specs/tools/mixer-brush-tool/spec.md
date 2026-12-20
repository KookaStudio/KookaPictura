# tools/mixer-brush-tool Specification

## Purpose
The Mixer Brush engine: blend paint from a brush's reservoir along a stroke.

## Requirements

### Requirement: Mixer Brush engine

`pictura_paint::mixer` SHALL apply a Mixer Brush dab to a layer's pixels. The
pickup SHALL be the tip-weighted, alpha-premultiplied average colour under the
dab. On a dry canvas (Wet 0) the dab SHALL deposit the reservoir and the load
SHALL not run down; on a wet canvas the deposit SHALL mix reservoir and pickup
with a canvas share of `Mix + (1 − Mix) × (1 − remaining load)`, the reservoir
SHALL absorb the pickup at a rate proportional to Wet × Mix, and the load SHALL
decrease per distance painted. A dry brush with no load SHALL deposit nothing.
Under a transparency lock the dab SHALL keep every pixel's alpha and leave
transparent pixels untouched.

#### Scenario: Dry paints the reservoir

- **WHEN** a Wet 0 dab with a red reservoir lands on white
- **THEN** the centre pixel is the reservoir red

#### Scenario: A full mix is a pure smear

- **WHEN** a Wet 100 / Mix 100 brush loaded with red strokes over white
- **THEN** the stroke leaves white

#### Scenario: A wet brush drags colour

- **WHEN** a wet brush strokes from a blue band into white
- **THEN** blue appears past the band's edge, thinned toward white

### Requirement: Mixer Brush tool

The Mixer Brush SHALL paint a live per-dab stroke on the active pixel layer
and record exactly one "Mixer Brush Tool" history state per stroke that
changed pixels. The brush's paint SHALL outlive the stroke: after a stroke it
SHALL be emptied when Clean after stroke is on, else set to the foreground when
Load after stroke is on, else keep what the stroke left. Alt-click SHALL load
the brush from the image, choosing a foreground colour SHALL load it, and the
options bar's Load Brush / Clean Brush SHALL load or empty it. The options bar
SHALL offer the load swatch, the after-stroke toggles, a Wet/Load/Mix preset
menu that follows the fields (Custom when none matches), Wet, Load, Mix, and
Flow (0–100 %), with Load and Mix disabled while Wet is 0.

#### Scenario: A wet stroke smears and carries paint

- **WHEN** the `mixer_brush_tool` self-test strokes a Wet/Load/Mix 100 brush loaded with white from a black band into white
- **THEN** one "Mixer Brush Tool" state is recorded, grey appears past the band, and the brush's paint is no longer pure white

#### Scenario: Clean after stroke empties the brush

- **WHEN** a stroke ends with Clean after stroke on
- **THEN** the brush's paint is transparent

#### Scenario: A preset sets the fields

- **WHEN** the preset menu picks "Wet, Heavy Mix"
- **THEN** Wet, Load, and Mix become 50, 50, and 60 and Mix is enabled

### Requirement: Mixer Brush engine applies Mode and Opacity

The Mixer Brush engine SHALL composite its deposit through the stroke's paint mode and SHALL cap it by the stroke's Opacity, using the same blend and coverage rules as the Brush.

#### Scenario: Multiply mixes through the backdrop [mx_mode_multiply]

- **WHEN** a Mixer dab with Mode Multiply deposits a colour over an opaque base
- **THEN** the pixel becomes the channel-wise product of the deposit and the base, matching the shared Multiply paint mode

#### Scenario: Opacity caps the deposit [mx_opacity_cap]

- **WHEN** a Mixer dab runs at Opacity 50 % over an opaque base
- **THEN** a covered pixel moves half way from its base colour to the full-opacity result

### Requirement: Mixer Brush bar matches CC

The Mixer Brush options bar SHALL NOT show a Mode or Opacity control, and a Mixer Brush stroke SHALL run in Normal mode at 100 % Opacity regardless of the Brush's settings. The bar SHALL show an enabled Sample All Layers checkbox that writes the Mixer options.

#### Scenario: The Mixer bar matches CC [mx_bar_cc]

- **WHEN** the Mixer Brush tool is active
- **THEN** the options bar shows no Mode or Opacity control and shows an enabled Sample All Layers checkbox that writes the Mixer options

### Requirement: Mixer Brush Sample All Layers

With Sample All Layers on, the Mixer Brush pickup SHALL average the colour under the dab from the visible composite, snapshotted when the stroke begins, instead of the active layer. The deposit SHALL still be written to the active layer. With it off the pickup SHALL read the active layer.

#### Scenario: The composite supplies the pickup [mx_sample_all]

- **WHEN** a wet dab lands on a white layer while the composite under it is blue and Sample All Layers is on
- **THEN** the deposit and the brush's paint take on blue, whereas with it off the dab leaves the white layer white

### Requirement: Mixer Brush mixing is an approximation

Adobe's Mixer Brush mixing and dry-out math is closed. The engine SHALL be documented as behavioural parity only, naming its limits: an approximated sampled load, a tip-weighted mean pickup, and photorust's rates and preset values. The Dry, Moist and Very Wet settings SHALL order by how much canvas colour a stroke carries.

#### Scenario: Presets order by wetness [mx_preset_order]

- **WHEN** the same red brush strokes from a blue band into white at Dry, Moist and Very Wet settings
- **THEN** Dry lays down pure red, Moist carries blue into the stroke, and Very Wet leaves the stroke with no red tint from the brush

### Requirement: Mixer Brush sampled load

The Current Brush Load menu SHALL provide a checkable Load Solid Colors Only option, initially off. Alt-click SHALL capture the visible composite under the brush tip, independent of Sample All Layers. Samples outside the document are transparent; partial transparency SHALL contribute in proportion to alpha. An entirely transparent sample SHALL leave the previous load unchanged. When enabled the sampled load SHALL be a uniform representative colour; when disabled it SHALL retain spatial colour variation. Loading foreground colour, Load Brush and Clean Brush SHALL replace or clear the sampled load. The load SHALL carry between strokes unless replaced or cleaned. The sampling operation SHALL NOT create a history entry.

#### Scenario: Solid sampled load [mx_load_solid]
- **WHEN** Load Solid Colors Only is enabled and a multicolour area is sampled and painted with Wet 0
- **THEN** the painted load has one uniform colour

#### Scenario: Varying sampled load [mx_load_texture]
- **WHEN** Load Solid Colors Only is disabled and the same multicolour area is sampled and painted with Wet 0
- **THEN** the painted load retains colour variation

#### Scenario: Load option and replacement [mx_load_controls]
- **WHEN** the menu option is toggled and a sampled load is replaced by foreground, Load Brush, or Clean Brush
- **THEN** the option reflects its setting and no sampled variation remains in the replacement load

#### Scenario: Sample All Layers pickup remains available [mx_load_sample_all]
- **WHEN** a wet Mixer stroke samples visible lower layers with Sample All Layers enabled and is repeated with it disabled
- **THEN** only the enabled stroke picks up the lower layers while both strokes paint the active layer

#### Scenario: Sample edges and transparent area [mx_load_edges]
- **WHEN** a load samples a partially transparent area at the document edge, then an entirely transparent area
- **THEN** the first uses alpha-weighted visible colour and the second leaves the load unchanged

#### Scenario: Load carries and creates no history [mx_load_carry]
- **WHEN** a varying load is sampled from the visible composite and used for consecutive dry strokes without clean or reload
- **THEN** both strokes preserve the load variation and sampling itself creates no history state

#### Scenario: Large sampled loads remain bounded [mx_load_bounded]
- **WHEN** a large varying load or a large wet uniform bristle load is used
- **THEN** the carried pigment representation remains bounded while preserving sampled variation

### Requirement: Mixer Brush numeric shortcuts

When the Mixer Brush owns canvas keyboard input, digit keys SHALL set Wet, Shift+digit SHALL set Flow, and Alt+Shift+digit SHALL set Mix using the standard paint percentage digit convention. A quick unmodified 00 SHALL set Wet and Mix to zero. The controls SHALL reflect the resulting values. Text input and shortcuts belonging to other tools SHALL remain unaffected. Mixer digit shortcuts SHALL NOT change layer opacity or fill or create layer history entries; the layer shortcuts SHALL remain functional in their own scope.

#### Scenario: Mixer numeric controls [mx_shortcuts]
- **WHEN** a Mixer user enters digits without modifiers, with Shift, and with Alt+Shift
- **THEN** Wet, Flow, and Mix respectively change and their controls reflect the values

#### Scenario: Quick zero reset [mx_zero]
- **WHEN** a Mixer user enters unmodified 00 in quick succession
- **THEN** Wet and Mix both become zero

#### Scenario: Layer shortcut collisions [mx_shortcut_collision]
- **WHEN** Mixer digit shortcuts are used on the canvas and layer shortcuts are used in their own scope
- **THEN** Mixer shortcuts change no layer opacity, fill or history, and the layer shortcuts remain functional

#### Scenario: Shortcut scope [mx_shortcut_scope]
- **WHEN** a text field has focus or a different tool is active
- **THEN** Mixer shortcuts do not intercept the input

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

The Mixer Brush options bar SHALL show a tool picker, brush tip picker, Brush Settings button, Current Brush Load swatch and adjacent menu button, automatic Load and Clean icon toggles, preset combo, Wet, Load, Mix, Flow, Airbrush, Angle, Roundness, Sample All Layers, and the pressure-size override in that order. Edits SHALL synchronize with Mixer and shared brush options.

#### Scenario: Mixer options bar order [mx_bar_order]
- **WHEN** the Mixer Brush page is built
- **THEN** its controls appear in the specified left-to-right order with a Custom preset entry

#### Scenario: Mixer options bar bindings [mx_bar_bindings]
- **WHEN** the Mixer options bar controls are edited or their buttons are clicked
- **THEN** Mixer percentages, tip fields, automatic Load and Clean, Sample All Layers, Airbrush and the pressure-size override update their corresponding options

### Requirement: Mixer Brush device input changes dab diameter

The Mixer Brush SHALL apply the selected Pen Pressure or Stylus Wheel size control and its configured minimum diameter to rendered dabs.

#### Scenario: Mixer dab width responds to device input [mx_dab_size_input]

- **WHEN** a Mixer Brush paints dabs at different values of the configured pressure or wheel control
- **THEN** the painted widths follow the size control in both modes

### Requirement: Mixer Brush loads paint within the tip

Alt-click SHALL weight the visible composite by the brush tip's coverage. Transparent covered pixels SHALL leave the previous load intact when no covered pixel contributes visible color. The varying load SHALL retain at most 64 samples per side.

#### Scenario: An opaque pixel outside the tip does not load paint [mx_load_tip_coverage]

- **WHEN** a narrow tip samples transparent pixels with opaque colors outside its coverage
- **THEN** the previous load remains and a later sample with visible tip coverage reflects only the covered color

#### Scenario: Large sampled loads remain compact [mx_load_banded]

- **WHEN** a large tip samples paint in varying mode
- **THEN** the load contains the covered color and has at most 64 samples per side

### Requirement: Mixer Brush Settings panel button

The Brush Settings button SHALL toggle the actual Brush panel. A panel on an icon rail SHALL open from its leaf and close back to that leaf. A panel in a full-width group SHALL activate its own tab in place and close that tab on a repeated press.

#### Scenario: Brush Settings follows the existing panel layout [mx_settings_panel_toggle]
- **WHEN** the Brush Settings button is used twice with the panel in an icon rail, then used with the same panel in a full-width column
- **THEN** the existing panel opens and closes as a flyout in the rail, and activates and closes its existing tab in the full-width column

### Requirement: Mixer Brush Load colour picker and menu

The Current Brush Load swatch SHALL open a dialog titled Color Picker (Mixer Brush Color). The application picker SHALL temporarily sample canvas colour with an eyedropper and show the Eyedropper in the toolbox and options bar. The Mixer Brush SHALL resume its presentation when the dialog finishes. Accepting a colour SHALL replace the reservoir and its varying texture without changing the foreground. Cancelling SHALL leave the previous load intact. Picking SHALL leave document history unchanged. The adjacent chevron SHALL open Load Brush, Clean Brush and Load Solid Colors Only.

#### Scenario: Pick a reservoir colour [mx_load_picker]
- **WHEN** a user opens the swatch and samples the canvas before accepting
- **THEN** the sampled colour becomes the only load, the foreground and history stay unchanged, and the Eyedropper presentation returns to the Mixer Brush and usual canvas input resumes

#### Scenario: Cancel the reservoir picker [mx_load_picker_cancel]
- **WHEN** a user opens the swatch with a varying load and cancels or closes the dialog after sampling
- **THEN** the original reservoir colour and varying texture remain, the sampler is disarmed, and the toolbox and options bar show the Mixer Brush

### Requirement: Mixer Brush Airbrush and pressure-size override

Airbrush SHALL apply repeated dabs during a held stroke and stop when the stroke ends or loses ownership. The pressure-size override SHALL use pen pressure regardless of the current brush preset control until turned off.

#### Scenario: Airbrush builds up during a hold [mx_airbrush_hold]
- **WHEN** a user holds the Mixer Brush still with the Airbrush toggle on
- **THEN** the deposited colour builds up while held, and the release stops the repeated dabs and commits one stroke

#### Scenario: Pressure toggle overrides the preset [mx_pressure_override]
- **WHEN** a user enables the pressure-size override and paints a low-pressure dab with a preset that does not control size with pressure
- **THEN** the dab is smaller than without the override, and the stored dynamics control is unchanged
