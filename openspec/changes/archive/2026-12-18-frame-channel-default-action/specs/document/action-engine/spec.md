## MODIFIED Requirements

### Requirement: Default library and reset

The system SHALL ship one project-authored default set named `Default Actions`
containing Vignette (selection), Frame Channel - 50 pixel, Duplicate Layer,
Flatten Image, Grayscale, and Resize to 1000 px, with a distinct button color
per action. Vignette (selection) SHALL be the first action and Frame Channel -
50 pixel SHALL be the second. Vignette (selection) SHALL contain, in order: Make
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
opacity 100%, Normal mode), and Select RGB channel. Resize to 1000 px SHALL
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
- **THEN** it contains only the six documented actions, each with a distinct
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
recorded. The session SHALL record the applied default-actions revision so that
a later deliberate deletion is not undone on the next launch.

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

## ADDED Requirements

### Requirement: Default Frame Channel action plays out of the box

The compiled-in `Default Actions` set SHALL include a `Frame Channel - 50 pixel`
action that replays without manual setup on the active document. It SHALL make
a full-document history snapshot, show the Stop message with Continue, convert
to RGB color mode, reset the Swatches panel, select all, duplicate the
selection as an alpha channel named "photo edge", double the canvas centered
with width and height at 200%, duplicate the "photo edge" channel four times
while translating each copy by +50/+50, -50/-50, -50/+50, and +50/-50 pixels
relative to its current position, create a masked-areas channel named
"Frame Edge" with RGB color 255/0/0 and opacity 50, load channel "new edge 4"
as the selection, add channels "new edge 3", "new edge 2", and "new edge 1",
subtract channel "photo edge", fill the active "Frame Edge" channel with white
at 100% opacity in Normal mode, and select the RGB channel. All command steps
SHALL be app-native with dialog replay off. The action SHALL leave the layer
stack and composite pixels unchanged apart from the canvas size, and the
"Frame Edge" channel SHALL hold a white 50-pixel frame ring around the original
canvas area. The action SHALL be independently authored and SHALL NOT claim
Adobe `.atn` preset provenance.

#### Scenario: Frame Channel replays on a 100-pixel document [ae_default_frame_channel_play]

- **WHEN** Frame Channel - 50 pixel is played on a 100×100 RGB document with
  Continue accepted at the Stop step
- **THEN** the canvas becomes 200×200, channels "photo edge", "new edge 1" …
  "new edge 4", and "Frame Edge" exist, "Frame Edge" is white on the outer
  50-pixel ring and black in the center, the RGB channel is active again, and
  playback finishes without an error
