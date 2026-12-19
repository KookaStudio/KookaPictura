## MODIFIED Requirements

### Requirement: Default library and reset

The system SHALL ship one project-authored default set named `Default Actions`
containing Vignette (selection), Frame Channel - 50 pixel, Wood Frame - 50
pixel, Cast Shadow (type), Water Reflection (type), Custom RGB to Grayscale,
Molten Lead, Sepia Toning (layer), Quadrant Colors, Save as Photoshop PDF,
Gradient Map, Duplicate Layer, Flatten Image, Grayscale, and Resize to 1000 px, with a button
color per action from the eight-color action palette. Vignette (selection)
SHALL be the first action, Frame Channel - 50 pixel SHALL be the second, Wood
Frame - 50 pixel SHALL be the third, Cast Shadow (type) SHALL be the fourth,
Water Reflection (type) SHALL be the fifth, Custom RGB to Grayscale SHALL be
the sixth, Molten Lead SHALL be the seventh, Sepia Toning (layer) SHALL be the
eighth, Quadrant Colors SHALL be the ninth, Save as Photoshop PDF SHALL be
the tenth, and Gradient Map SHALL be the eleventh. Vignette (selection) SHALL contain, in order: Make
snapshot, Feather (radius 5 pixels), Layer Via Copy, Show current layer (With
Toggle Others), Make layer, Fill (white, opacity 100%, Normal mode), and Move
current layer (to previous layer). Frame Channel - 50 pixel SHALL contain, in
order: Make snapshot, Stop (message "Image size must be a minimum of 100
pixels wide and tall." with Continue), Convert Mode (RGB color mode), Reset
Swatches, Set Selection (all), Duplicate Selection (name "photo edge"), Canvas
Size (width 200%, height 200%, center), four groups of Select channel "photo
edge", Duplicate current channel ("new edge 1" … "new edge 4"), and Transform
current layer (relative positions +50/+50, -50/-50, -50/+50, +50/-50), Make
channel "Frame Edge" (masked areas, RGB 255/0/0, opacity 50), Set Selection
(channel "new edge 4"), Add channel "new edge 3", "new edge 2", "new edge 1"
to the selection, Subtract channel "photo edge" from the selection, Fill
(white, opacity 100%, Normal mode), and Select RGB channel. Wood Frame - 50
pixel SHALL contain, in order: Play action "Frame Channel - 50 pixel" of set
"Default Actions", Make layer (Using: layer, Name: "Frame"), Set Foreground
Color (CMYK color, Cyan 18.82, Magenta 27.84, Yellow 37.65, Black 31.369),
Fill (Using: foreground color, Opacity: 100%, Mode: normal), Add Noise (Amount:
30, Distribution: gaussian, With Monochromatic), Motion Blur (Angle: 0,
Distance: 10), Set Layer Styles of current layer (To: layer styles, Global
Angle: -55°, Bevel & Emboss: bevel & emboss, Highlight Opacity: 55%, Shadow
Opacity: 40%, Style: inner bevel, Depth: 15 pixels, Size: 8 pixels), Set
Selection (To: channel "photo edge"), Select forward layer, Fill (Using: gray,
Opacity: 1%, Mode: normal), Layer Via Copy, Set Layer Styles of current layer
(To: layer styles, Inner Shadow: inner shadow, Distance: 10 pixels, Size: 40
pixels), Set Selection (To: channel "Frame Edge"), Add channel "photo edge"
(To: Selection), Crop, Delete channel "Frame Edge", Delete channel "new edge
4", Delete channel "new edge 3", Delete channel "new edge 2", Delete channel
"new edge 1", Delete channel "photo edge", and Set Selection (To: none). Cast
Shadow (type) SHALL contain, in order: Make snapshot (From: Current History
State, Using: full document), Convert Mode (To: RGB color mode), Rasterize Type
Layer, Duplicate current layer (Name: "Shadow"), Transform current layer
(Center: side, Translate: 0 Inches, 0 Inches, Height: -55.1%, Distort: 0%,
0.3%), Fill (Using: gray, Opacity: 100%, Mode: normal, With Preserve
Transparency), Gaussian Blur (Radius: 2.8), Set current layer (To: layer, Mode:
multiply), and Set current layer (To: layer, Opacity: 75%). Water Reflection
(type) SHALL contain, in order: Make snapshot (From: Current History State,
Using: full document), Convert Mode (To: RGB color mode, Rasterize Type Layer),
Duplicate current layer (Name: "reflection"), Transform current layer (Center:
side, Translate: 0 Inches, 0 Inches, Height: -59.1%, Distort: 0%, 0.2%),
Ripple (Amount: 351, Size: Small), Motion Blur (Angle: 0, Distance: 15),
Hue/Saturation (Without Colorize, Adjustment: hue/saturation adjustment list,
hue/saturation adjustment, Hue: 0, Saturation: -20, Lightness: 0), and Set
current layer (To: layer, Opacity: 65%). Custom RGB to Grayscale SHALL contain,
in order: Make snapshot (From: Current History State, Using: full document),
Channel Mixer (With Monochromatic, Output Black: is a mixture of, Red: 24,
Green: 68, Blue: 8), and Convert Mode (To: grayscale mode). Molten Lead SHALL
contain, in order: Make snapshot (From: Current History State, Using: full
document), Convert Mode (To: RGB color mode), Reset Swatches, Make layer, Fill
(Using: gray, Opacity: 100%, Mode: normal), Clouds, Find Edges, Levels
(Adjustment: levels adjustment list, levels adjustment, Channel: composite
channel, Input: 223, 255), Curves (Adjustment: curves adjustment list, curves
adjustment, Channel: composite channel, Curve: point list, point: 0, 0, point:
173, 233, point: 255, 255), Invert, Plaster (Image Balance: 8, Smoothness: 8,
Light Direction: Left), and Unsharp Mask (Radius: 1, Amount: 450, Threshold:
21). Sepia Toning (layer) SHALL contain, in order: Make snapshot (From: Current
History State, Using: full document), Make layer, Merge Visible (With
Duplicate), Desaturate, and Make (New: adjustment layer, With Clipping Mask,
Type: hue/saturation, With Colorize, Adjustment: hue/saturation adjustment
list, hue/saturation adjustment, Hue: 30, Saturation: 25, Lightness: 0).
Quadrant Colors SHALL contain, in order: Make snapshot (From: Current History
State, Using: full document), Convert Mode (To: RGB color mode), Duplicate
current layer, Desaturate, Levels (Adjustment: levels adjustment list, levels
adjustment, Channel: composite channel, Gamma: 1.1), Curves (Adjustment: curves
adjustment list, curves adjustment, Channel: composite channel, Curve: point
list, point: 0, 0, point: 37, 30, point: 223, 230, point: 255, 255), Set
Selection (To: rectangle, Top: 0%, Left: 0%, Bottom: 50.2%, Right: 50.1%),
Color Balance (Shadow Levels: 0, 0, 0, Midtone Levels: 35, -35, -35, Highlight
Levels: 0, 0, 0, With Preserve Luminosity), Set Selection (To: rectangle, Top:
0%, Left: 50.1%, Bottom: 50.2%, Right: 100%), Color Balance (Shadow Levels: 0,
0, 0, Midtone Levels: -30, 20, -30, Highlight Levels: 0, 0, 0, With Preserve
Luminosity), Set Selection (To: rectangle, Top: 50.2%, Left: 0%, Bottom: 100%,
Right: 50.1%), Color Balance (Shadow Levels: 0, 0, 0, Midtone Levels: -35, 0,
20, Highlight Levels: 0, 0, 0, With Preserve Luminosity), Set Selection (To:
rectangle, Top: 50.2%, Left: 50.1%, Bottom: 100%, Right: 100%), Color Balance
(Shadow Levels: 0, 0, 0, Midtone Levels: 3, 0, -65, Highlight Levels: 0, 0, 0,
With Preserve Luminosity), and Set Selection (To: none). Save as Photoshop PDF
SHALL contain one enabled Save step (`file.saveAs`) with dialog replay required,
carrying As: Photoshop PDF, Preset: “High Quality Print”, Description: “Use
these settings to create PDF documents for quality printing.”, Downsample
Size: 300 per inch, Downsample Threshold: 450 per inch, Compression Type: 7,
Registry Name: “”, and With Lower Case. Gradient Map SHALL contain, in order:
Make snapshot (From: Current History State, Using: full document), Convert Mode
(To: RGB color mode), Make adjustment layer (Using: adjustment layer, Opacity:
70%, Type: gradient map, With: gradient, Name: “Blue, Red, Yellow”, Form: custom
stops, Interpolation: 4096, Colors: color stop list, color stops at location 0
color #0700b2, location 2048 color #ff0000, location 4096 color #fffc00,
Transparency: transparency stop list, opacity 100% at locations 0 and 4096,
Midpoint: 50), and Set current layer (To: layer, Mode: overlay). Resize to 1000
px SHALL record Image Size with width 1000 px, constrain-proportions on, and
Bicubic resampling. The default set SHALL contain no Adobe preset action and
SHALL NOT be discovered as an installed `.atn` set. Reset Actions SHALL replace
the library with the default set on OK and append it on Append; Append SHALL
use a unique name (`Default Actions 2`, …) when the default set already exists.
Clear All Actions SHALL empty the library.

#### Scenario: Reset replaces the library [ae_reset_replace]

- **WHEN** Reset Actions is confirmed with OK
- **THEN** the library contains exactly the default set

#### Scenario: Reset appends the default set [ae_reset_append]

- **WHEN** Reset Actions is confirmed with Append
- **THEN** the existing library is kept and the default set is appended

#### Scenario: Clear All empties the library [ae_clear_all]

- **WHEN** Clear All Actions is confirmed
- **THEN** the library has no sets and the panel shows its empty state

#### Scenario: Default set is project-authored [ae_default_provenance]

- **WHEN** the default set is inspected
- **THEN** it contains only the fifteen documented actions, uses the eight
  action palette colors, and has no Adobe preset name

#### Scenario: Vignette action has the documented steps [ae_vignette_steps]

- **WHEN** the Vignette (selection) action is inspected
- **THEN** it is the first action in `Default Actions`, has seven enabled steps
  with modal replay off in the documented order, and carries the documented
  command ids and parameter values

#### Scenario: Frame Channel action has the documented steps [ae_frame_channel_steps]

- **WHEN** the Frame Channel - 50 pixel action is inspected
- **THEN** it is the second action in `Default Actions`, has 27 enabled steps
  with modal replay off in the documented order, and carries the documented
  command ids and parameter values

#### Scenario: Wood Frame action has the documented steps [ae_wood_frame_steps]

- **WHEN** the Wood Frame - 50 pixel action is inspected
- **THEN** it is the third action in `Default Actions`, has 22 enabled steps
  with modal replay off in the documented order, plays `Frame Channel - 50
  pixel`, and carries the documented command ids and parameter values

#### Scenario: Cast Shadow action has the documented steps [ae_cast_shadow_steps]

- **WHEN** the Cast Shadow (type) action is inspected
- **THEN** it is the fourth action in `Default Actions`, has nine enabled steps
  with modal replay off in the documented order, and carries the documented
  command ids and parameter values

#### Scenario: Water Reflection action has the documented steps [ae_water_reflection_steps]

- **WHEN** the Water Reflection (type) action is inspected
- **THEN** it is the fifth action in `Default Actions`, has eight enabled steps
  with modal replay off in the documented order, and carries the documented
  command ids and parameter values

#### Scenario: Custom RGB to Grayscale action has the documented steps [ae_custom_rgb_to_grayscale_steps]

- **WHEN** the Custom RGB to Grayscale action is inspected
- **THEN** it is the sixth action in `Default Actions`, has three enabled steps
  with modal replay off in the documented order, and carries the documented
  command ids and parameter values

#### Scenario: Molten Lead action has the documented steps [ae_molten_lead_steps]

- **WHEN** the Molten Lead action is inspected
- **THEN** it is the seventh action in `Default Actions`, has twelve enabled
  steps with modal replay off in the documented order, and carries the
  documented command ids and parameter values

#### Scenario: Sepia Toning action has the documented steps [ae_sepia_toning_steps]

- **WHEN** the Sepia Toning (layer) action is inspected
- **THEN** it is the eighth action in `Default Actions`, has five enabled steps
  with modal replay off in the documented order, and carries the documented
  command ids and parameter values

#### Scenario: Quadrant Colors action has the documented steps [ae_quadrant_colors_steps]

- **WHEN** the Quadrant Colors action is inspected
- **THEN** it is the ninth action in `Default Actions`, has fifteen enabled
  steps with modal replay off in the documented order, and carries the
  documented command ids and parameter values

#### Scenario: Save as Photoshop PDF action has the documented step [ae_save_as_photoshop_pdf_steps]

- **WHEN** the Save as Photoshop PDF action is inspected
- **THEN** it is the tenth action in `Default Actions`, has one enabled Save
  step with dialog replay required, command `file.saveAs`, and the documented
  PDF parameter values

#### Scenario: Gradient Map action has the documented steps [ae_gradient_map_steps]

- **WHEN** the Gradient Map action is inspected
- **THEN** it is the eleventh action in `Default Actions`, has four enabled
  steps with modal replay off in the documented order, and carries the
  documented command ids and parameter values

### Requirement: Persisted palettes upgrade compiled-in default actions

When loading an `Actions Palette.psp` written before a new compiled-in default
action existed, the system SHALL add the missing compiled-in default actions to
the `Default Actions` set once. Existing actions, edits, and order SHALL be
preserved, and the new Vignette (selection) action SHALL be inserted first.
Revision 2 SHALL update an existing Vignette action's Fill step to fill the
whole layer, and revision 3 SHALL clear modal dialog replay from an existing
Vignette action's command steps. Revision 4 SHALL add a missing Frame Channel -
50 pixel action after Vignette (before Duplicate Layer when present), without
re-adding an action the user deliberately deleted after its revision was
recorded. Revision 5 SHALL add a missing Wood Frame - 50 pixel action after
Frame Channel (before Duplicate Layer when present), without re-adding an
action the user deliberately deleted after its revision was recorded. Revision
6 SHALL add a missing Cast Shadow (type) action after Wood Frame (before
Duplicate Layer when present), without re-adding an action the user
deliberately deleted after its revision was recorded. Revision 7 SHALL add a
missing Water Reflection (type) action after Cast Shadow (before Duplicate
Layer when present), without re-adding an action the user deliberately deleted
after its revision was recorded. Revision 8 SHALL add a missing Custom RGB to
Grayscale action after Water Reflection (before Duplicate Layer when present),
without re-adding an action the user deliberately deleted after its revision
was recorded. Revision 9 SHALL add a missing Molten Lead action after Custom
RGB to Grayscale (before Duplicate Layer when present), without re-adding an
action the user deliberately deleted after its revision was recorded. Revision
10 SHALL add a missing Sepia Toning (layer) action after Molten Lead (before
Duplicate Layer when present), without re-adding an action the user
deliberately deleted after its revision was recorded. Revision 11 SHALL add a
missing Quadrant Colors action after Sepia Toning (layer) (before Duplicate
Layer when present), without re-adding an action the user deliberately deleted
after its revision was recorded. Revision 12 SHALL add a missing Save as
Photoshop PDF action after Quadrant Colors (before Duplicate Layer when
present), without re-adding an action the user deliberately deleted after its
revision was recorded. Revision 13 SHALL add a missing Gradient Map action
after Save as Photoshop PDF (before Duplicate Layer when present), without
re-adding an action the user deliberately deleted after its revision was
recorded. The session SHALL record the applied default-actions
revision so that a later deliberate deletion is not undone on the next launch.

#### Scenario: Older palette gains Vignette [ae_default_palette_upgrade]

- **WHEN** the app starts with a persisted palette whose `Default Actions` set
  lacks Vignette (selection), or has an older Vignette action with a Fill step
  without whole-layer scope or with modal dialog replay enabled on its command
  steps, and the recorded revision is below the current one
- **THEN** Vignette (selection) is inserted first if missing, its existing Fill
  step gains whole-layer scope, its command steps replay without dialogs,
  existing actions remain, and the current default-actions revision is persisted

#### Scenario: Older palette gains Frame Channel [ae_default_palette_frame_channel]

- **WHEN** the app starts with a persisted palette whose `Default Actions` set
  lacks Frame Channel - 50 pixel and the recorded revision is below 4
- **THEN** Frame Channel - 50 pixel is inserted after Vignette, existing actions
  keep their order, and revision 4 is persisted

#### Scenario: Older palette gains Wood Frame [ae_default_palette_wood_frame]

- **WHEN** the app starts with a persisted palette whose `Default Actions` set
  lacks Wood Frame - 50 pixel and the recorded revision is below 5
- **THEN** Wood Frame - 50 pixel is inserted after Frame Channel, existing
  actions keep their order, and revision 5 is persisted

#### Scenario: Older palette gains Cast Shadow [ae_default_palette_cast_shadow]

- **WHEN** the app starts with a persisted palette whose `Default Actions` set
  lacks Cast Shadow (type) and the recorded revision is below 6
- **THEN** Cast Shadow (type) is inserted after Wood Frame, existing actions
  keep their order, and revision 6 is persisted

#### Scenario: Older palette gains Water Reflection [ae_default_palette_water_reflection]

- **WHEN** the app starts with a persisted palette whose `Default Actions` set
  lacks Water Reflection (type) and the recorded revision is below 7
- **THEN** Water Reflection (type) is inserted after Cast Shadow, existing
  actions keep their order, and revision 7 is persisted

#### Scenario: Older palette gains Custom RGB to Grayscale [ae_default_palette_custom_rgb_to_grayscale]

- **WHEN** the app starts with a persisted palette whose `Default Actions` set
  lacks Custom RGB to Grayscale and the recorded revision is below 8
- **THEN** Custom RGB to Grayscale is inserted after Water Reflection, existing
  actions keep their order, and revision 8 is persisted

#### Scenario: Older palette gains Molten Lead [ae_default_palette_molten_lead]

- **WHEN** the app starts with a persisted palette whose `Default Actions` set
  lacks Molten Lead and the recorded revision is below 9
- **THEN** Molten Lead is inserted after Custom RGB to Grayscale, existing
  actions keep their order, and revision 9 is persisted

#### Scenario: Older palette gains Sepia Toning [ae_default_palette_sepia_toning]

- **WHEN** the app starts with a persisted palette whose `Default Actions` set
  lacks Sepia Toning (layer) and the recorded revision is below 10
- **THEN** Sepia Toning (layer) is inserted after Molten Lead, existing actions
  keep their order, and revision 10 is persisted

#### Scenario: Older palette gains Quadrant Colors [ae_default_palette_quadrant_colors]

- **WHEN** the app starts with a persisted palette whose `Default Actions` set
  lacks Quadrant Colors and the recorded revision is below 11
- **THEN** Quadrant Colors is inserted after Sepia Toning (layer), existing
  actions keep their order, and revision 11 is persisted

#### Scenario: Older palette gains Save as Photoshop PDF [ae_default_palette_save_as_photoshop_pdf]

- **WHEN** the app starts with a persisted palette whose `Default Actions` set
  lacks Save as Photoshop PDF and the recorded revision is below 12
- **THEN** Save as Photoshop PDF is inserted after Quadrant Colors, existing
  actions keep their order, and revision 12 is persisted

#### Scenario: Older palette gains Gradient Map [ae_default_palette_gradient_map]

- **WHEN** the app starts with a persisted palette whose `Default Actions` set
  lacks Gradient Map and the recorded revision is below 13
- **THEN** Gradient Map is inserted after Save as Photoshop PDF, existing
  actions keep their order, and revision 13 is persisted

## ADDED Requirements

### Requirement: Default Gradient Map action plays out of the box

The compiled-in `Default Actions` set SHALL include a `Gradient Map` action
that replays without manual setup on the active RGB document. It SHALL make a
full-document history snapshot of the current history state, convert the
document to RGB mode, create a Gradient Map adjustment layer with the
"Blue, Red, Yellow" custom gradient (color stops #0700b2 at location 0,
#ff0000 at 2048, and #fffc00 at 4096, opaque transparency stops at 0 and 4096,
midpoint 50), Opacity 70%, and set the current layer's blend mode to Overlay.
All four steps SHALL replay without dialogs and finish without an error,
leaving a gradient-map adjustment layer at Overlay blend mode and 70% opacity
whose composite differs from the backdrop. The action SHALL be independently
authored and SHALL NOT claim Adobe `.atn` preset provenance.

#### Scenario: Gradient Map replays on an RGB document [ae_default_gradient_map_play]

- **WHEN** Gradient Map is played on an RGB document
- **THEN** the snapshot, RGB conversion, Blue-Red-Yellow gradient-map adjustment
  layer at 70% opacity, and Overlay blend mode replay and playback finishes
  without an error
