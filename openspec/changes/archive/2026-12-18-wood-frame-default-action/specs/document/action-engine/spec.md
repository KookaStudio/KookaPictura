## MODIFIED Requirements

### Requirement: Default library and reset

The system SHALL ship one project-authored default set named `Default Actions`
containing Vignette (selection), Frame Channel - 50 pixel, Wood Frame - 50
pixel, Duplicate Layer, Flatten Image, Grayscale, and Resize to 1000 px, with a
distinct button color per action. Vignette (selection) SHALL be the first
action, Frame Channel - 50 pixel SHALL be the second, and Wood Frame - 50 pixel
SHALL be the third. Vignette (selection) SHALL contain, in order: Make
snapshot, Feather (radius 5 pixels), Layer Via Copy, Show current layer (With
Toggle Others), Make layer, Fill (white, opacity 100%, Normal mode), and Move
current layer (to previous layer). Frame Channel - 50 pixel SHALL contain, in
order: Make snapshot, Stop (message "Image size must be a minimum of 100 pixels
wide and tall." with Continue), Convert Mode (RGB color mode), Reset Swatches,
Set Selection (all), Duplicate Selection (name "photo edge"), Canvas Size
(width 200%, height 200%, center), four groups of Select channel "photo edge",
Duplicate current channel ("new edge 1" … "new edge 4"), and Transform current
layer (relative positions +50/+50, -50/-50, -50/+50, +50/-50), Make channel
"Frame Edge" (masked areas, RGB 255/0/0, opacity 50), Set Selection (channel
"new edge 4"), Add channel "new edge 3", "new edge 2", "new edge 1" to the
selection, Subtract channel "photo edge" from the selection, Fill (white,
opacity 100%, Normal mode), and Select RGB channel. Wood Frame - 50 pixel SHALL
contain, in order: Play action "Frame Channel - 50 pixel" of set "Default
Actions", Make layer (Using: layer, Name: "Frame"), Set Foreground Color (CMYK
color, Cyan 18.82, Magenta 27.84, Yellow 37.65, Black 31.369), Fill (Using:
foreground color, Opacity: 100%, Mode: normal), Add Noise (Amount: 30,
Distribution: gaussian, With Monochromatic), Motion Blur (Angle: 0, Distance:
10), Set Layer Styles of current layer (To: layer styles, Global Angle: -55°,
Bevel & Emboss: bevel & emboss, Highlight Opacity: 55%, Shadow Opacity: 40%,
Style: inner bevel, Depth: 15 pixels, Size: 8 pixels), Set Selection (To:
channel "photo edge"), Select forward layer, Fill (Using: gray, Opacity: 1%,
Mode: normal), Layer Via Copy, Set Layer Styles of current layer (To: layer
styles, Inner Shadow: inner shadow, Distance: 10 pixels, Size: 40 pixels), Set
Selection (To: channel "Frame Edge"), Add channel "photo edge" (To: Selection),
Crop, Delete channel "Frame Edge", Delete channel "new edge 4", Delete channel
"new edge 3", Delete channel "new edge 2", Delete channel "new edge 1", Delete
channel "photo edge", and Set Selection (To: none). Resize to 1000 px SHALL
record Image Size with width 1000 px, constrain-proportions on, and Bicubic
resampling. The default set SHALL contain no Adobe preset action and SHALL NOT
be discovered as an installed `.atn` set. Reset Actions SHALL replace the
library with the default set on OK and append it on Append; Append SHALL use a
unique name (`Default Actions 2`, …) when the default set already exists. Clear
All Actions SHALL empty the library.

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
- **THEN** it contains only the seven documented actions, each with a distinct
  color, and no Adobe preset name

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
action the user deliberately deleted after its revision was recorded. The
session SHALL record the applied default-actions revision so that a later
deliberate deletion is not undone on the next launch.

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

## ADDED Requirements

### Requirement: Default Wood Frame action plays out of the box

The compiled-in `Default Actions` set SHALL include a `Wood Frame - 50 pixel`
action that replays without manual setup on the active document. It SHALL play
`Frame Channel - 50 pixel` from the same set, make a new layer named "Frame",
set the foreground colour to the recorded CMYK colour, fill the frame selection
with the foreground colour at 100% opacity in Normal mode, apply Add Noise
(amount 30, Gaussian, monochromatic) and Motion Blur (angle 0, distance 10) to
the frame layer, set global light to -55° and apply Bevel & Emboss (highlight
opacity 55%, shadow opacity 40%, inner bevel, depth 15, size 8), select channel
"photo edge", select the next forward layer (wrapping from the top layer to the
bottom), fill the current layer with gray at 1% opacity in Normal mode inside
the selection, run Layer Via Copy, apply an Inner Shadow (distance 10, size 40)
to the copy, select channel "Frame Edge", add channel "photo edge" to the
selection, crop to the selection bounds, delete channels "Frame Edge", "new edge
4", "new edge 3", "new edge 2", "new edge 1", and "photo edge", and clear the
selection. All steps SHALL replay without dialogs; the action SHALL finish
without an error, leave the frame layer above the copied image layer and the
original layer, and remove every temporary alpha channel. The action SHALL be
independently authored and SHALL NOT claim Adobe `.atn` preset provenance.

#### Scenario: Wood Frame replays on a 100-pixel document [ae_default_wood_frame_play]

- **WHEN** Wood Frame - 50 pixel is played on a 100×100 RGB document with
  Continue accepted at the nested Stop step
- **THEN** the canvas becomes 200×200, a "Frame" layer with Bevel & Emboss
  sits above a copied image layer with Inner Shadow and the original layer,
  the foreground colour is the recorded CMYK colour, all temporary channels are
  deleted, the selection is cleared, and playback finishes without an error
