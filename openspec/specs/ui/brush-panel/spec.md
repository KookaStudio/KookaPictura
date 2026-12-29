# ui/brush-panel Specification

## Purpose
The Brush panel: presets, tip shape, and dynamics for the active brush.

## Requirements

### Requirement: Brush panel

`Window > Panels > Brush` (shortcut F5) SHALL show or hide a Brush panel whose
Brush Tip Shape page edits the brush shared by every painting tool: Size
(1–5000 px), Flip X, Flip Y, Angle (−180–180°), Roundness (1–100 %),
Hardness (0–100 %), and Spacing (1–1000 % of the size), plus a row of round
tip presets that set Size and Hardness. The page SHALL also offer a Bristle Tip
toggle with Shape, Bristles (0–100 %), Length (0–500 %), Thickness (0–200 %),
and Stiffness (0–100 %); while the toggle is on, Hardness and Roundness SHALL
be disabled because a bristle tip has neither. The page SHALL show a tip-shape
indicator and a stroke preview painted by the engine with the current tip, and
SHALL follow tip changes made elsewhere.

The option-set list SHALL also offer Shape Dynamics, Scattering, Texture, Dual
Brush, Color Dynamics, Transfer, and Brush Pose. Each SHALL have an enable
checkbox that turns the set on or off without discarding its values, a page on
the right with its controls, and a padlock that retains the set across preset
switches. The list SHALL show the set's values when selected and SHALL follow
changes made elsewhere. The Texture page SHALL enable Minimum Depth, Depth
Jitter, and Depth Control only while Texture Each Tip is on. The Dual Brush
page SHALL list the round tips followed by every sampled tip in the Brushes
preset library, and SHALL offer a Flip checkbox and a Use Sample Size button
that is enabled only while a sampled tip is chosen and sets Size to the
sample's longer side. A chosen sampled tip SHALL stay listed under its name
after it leaves the library.

The list SHALL end with the Noise, Wet Edges, Build-up, Smoothing, and Protect
Texture toggles: each SHALL be checkable, SHALL have a page describing it, and
SHALL have no padlock. Wet Edges SHALL be the brush's Wet Edges flag that
presets set, and SHALL follow changes made elsewhere. No row SHALL be a
disabled placeholder.

The panel's Brush Presets button SHALL be enabled and SHALL open the shared
Brush Preset picker anchored below the button.

#### Scenario: Brush Presets opens the picker

- **WHEN** the Brush panel's Brush Presets button is clicked
- **THEN** the Brush Preset picker is shown below the button

#### Scenario: Roundness reaches the brush

- **WHEN** the `brush_panel` self-test sets Roundness to 30 %
- **THEN** the controller's roundness is 30 and the stroke preview has painted pixels

#### Scenario: A flattened tip paints wide

- **WHEN** a 20 px, 30 % round, 0° Brush dab lands on white
- **THEN** pixels 7 px beside the centre are painted and pixels 7 px below it are not

#### Scenario: A dynamics row opens its page

- **WHEN** Shape Dynamics is selected in the option-set list
- **THEN** its size, angle, roundness, and minimum controls are shown and editable

#### Scenario: A set checkbox writes the model

- **WHEN** the Scattering checkbox is cleared
- **THEN** the stroke uses no scatter or count dynamics and the stored values remain

#### Scenario: A padlock retains a set

- **WHEN** the Color Dynamics padlock is clicked and a brush preset is applied
- **THEN** the lock shows on the row and the preset leaves Color Dynamics unchanged

#### Scenario: Bristle controls write the model

- **WHEN** the Bristle Tip toggle is checked, the Shape is set to Flat Fan, and
  Bristles, Length, Thickness, and Stiffness are changed
- **THEN** the controller's bristle tip reports those values and the preview
  paints a bristle mark

#### Scenario: Bristle disables hardness

- **WHEN** the Bristle Tip toggle is checked
- **THEN** Hardness and Roundness are disabled while the bristle fields are
  enabled

#### Scenario: Tablet tilt reaches the stroke

- **WHEN** a tablet event reports tilt and rotation over the canvas
- **THEN** the next dab's dynamics receive those values

#### Scenario: Every set row is live

- **WHEN** each of Texture, Dual Brush, Noise, Wet Edges, Smoothing, and Protect Texture is selected
- **THEN** the row is enabled and checkable, its page opens with no "not implemented" text, and only Texture and Dual Brush enable the padlock

#### Scenario: The Texture page writes the model

- **WHEN** the Texture row is checked and Pattern, Mode, Invert, Scale, Depth, and Contrast are changed
- **THEN** the brush's texture values match, and the Mode list has the ten CS6 modes

#### Scenario: Each Tip gates the depth variance

- **WHEN** Texture Each Tip is off and then turned on
- **THEN** Minimum Depth, Depth Jitter, and Depth Control are disabled and then enabled

#### Scenario: The Dual Brush page writes the model

- **WHEN** the Dual Brush row is checked, a Soft Round tip is chosen, and Size, Mode, Count, Both Axes, and Flip are changed
- **THEN** the brush's secondary size, hardness, mode, count, axes, and flip match, and Use Sample Size is disabled

#### Scenario: Toggle rows follow the brush

- **WHEN** the Noise, Smoothing, Wet Edges, and Protect Texture rows are checked, then Wet Edges and Noise are cleared elsewhere
- **THEN** the brush reports each toggle and the rows follow the outside change

#### Scenario: The sets reach the stroke

- **WHEN** the panel's stroke preview is painted with Dual Brush and then with Texture on
- **THEN** each paints fewer pixels than the plain tip, and turning them off restores the plain preview

#### Scenario: A library sampled tip becomes the secondary tip

- **WHEN** a sampled brush is in the Brushes library and it is chosen in the Dual Brush tip list, then Size is changed and Use Sample Size is clicked
- **THEN** the brush holds the row's bytes and name, Size returns to the sample's size, and choosing a round tip clears the sampled tip and disables Use Sample Size

#### Scenario: A sampled secondary tip reaches the stroke

- **WHEN** the panel's stroke preview is painted with Dual Brush using a round tip and then the library's sampled tip
- **THEN** the two previews differ

#### Scenario: A removed sampled tip stays listed

- **WHEN** the chosen sampled tip's row is removed from the Brushes library
- **THEN** the tip list still shows it selected under its saved name

#### Scenario: Shapes list in Photoshop's order [bp_bristle_shapes]

- **WHEN** the bristle Shape list is opened
- **THEN** it reads Round Point, Blunt, Curve, Angle, Fan and then the same five Flat shapes, and each choice is stored and shown again

### Requirement: Shared brush tip

The Brush, Pencil, Color Replacement, Mixer Brush, Clone Stamp, Pattern Stamp,
and History Brush SHALL paint with the panel's Roundness, Angle, and Spacing.
A single Flip X or Flip Y SHALL mirror the painted tip's angle, and both
together SHALL leave it unchanged.

#### Scenario: One flip mirrors the angle

- **WHEN** the angle is 30° and only Flip X is on
- **THEN** the tools paint with an angle of −30°

### Requirement: Tip preset glyphs follow the theme family

The round tip presets in the Brush panel SHALL draw their tip glyph and size
label in the active family's icon ink — light on the dark family and dark grey on
the light family — so the presets stay visible on either panel surface. The
panel SHALL regenerate those glyphs when the palette or style changes, so a live
family switch follows into the cached icons.

#### Scenario: Tip presets stay visible in the light family [bp_light_tip_ink]

- **WHEN** the light family is applied to an open Brush panel
- **THEN** every tip preset glyph and size label repaints in dark icon ink and
  contrasts with the light panel surface

### Requirement: Brush panel stroke preview follows the theme family

The Brush panel's engine stroke preview SHALL draw in the active family's icon
ink — light on the dark family and dark grey on the light family — so the stroke
stays visible on either panel surface. The panel SHALL regenerate the preview
when the palette or style changes, so a live family switch follows.

#### Scenario: The stroke preview stays visible in the light family [bp_light_stroke_ink]

- **WHEN** the light family is applied to an open Brush panel
- **THEN** the stroke preview's painted pixels repaint in dark icon ink and
  contrast with the light panel surface

### Requirement: Turnable bristle preview

While the Bristle Tip toggle is on, the Brush Tip Shape page SHALL show the
bristle head. A drag or the arrow keys SHALL turn it around its handle and
toward the viewer, and a double-click or Home SHALL restore the opening view.
The view SHALL follow the bristle settings, the angle, and the Brush Pose
overrides, with the tilt shown only when Brush Projection is on. It SHALL work
without a GPU.

#### Scenario: The preview follows the toggle [bp_preview_toggle]

- **WHEN** the Bristle Tip toggle is turned on and then off
- **THEN** the bristle preview is shown and then hidden

#### Scenario: Drag and keys turn the preview [bp_preview_turns]

- **WHEN** the preview is dragged, double-clicked, and turned with the arrow keys and Home
- **THEN** the drawing turns with the drag and the keys, pitch stops at 90 degrees, and double-click and Home restore the opening view

#### Scenario: The preview follows the settings [bp_preview_settings]

- **WHEN** the Shape, Length, angle, or a projected Brush Pose tilt changes
- **THEN** the drawing changes, and a Brush Pose tilt without Brush Projection leaves it alone
