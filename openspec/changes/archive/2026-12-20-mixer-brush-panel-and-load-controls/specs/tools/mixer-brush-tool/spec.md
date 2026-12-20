## MODIFIED Requirements

### Requirement: Mixer Brush options bar layout

The Mixer Brush options bar SHALL show a tool picker, brush tip picker, Brush Settings button, Current Brush Load swatch and adjacent menu button, automatic Load and Clean icon toggles, preset combo, Wet, Load, Mix, Flow, Airbrush, Angle, Roundness, Sample All Layers, and the pressure-size override in that order. Edits SHALL synchronize with Mixer and shared brush options.

#### Scenario: Mixer options bar order [mx_bar_order]
- **WHEN** the Mixer Brush page is built
- **THEN** its controls appear in the specified left-to-right order with a Custom preset entry

#### Scenario: Mixer options bar bindings [mx_bar_bindings]
- **WHEN** the Mixer options bar controls are edited or their buttons are clicked
- **THEN** Mixer percentages, tip fields, automatic Load and Clean, Sample All Layers, Airbrush and the pressure-size override update their corresponding options

## ADDED Requirements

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
