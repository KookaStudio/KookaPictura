# document/action-engine Specification

## Purpose
A serializable, recordable action library that plays command steps through the
same command layer as the UI, so the Actions panel, future droplets, batch
processing, and scripting share one execution path.

## Requirements

### Requirement: Action library model

The system SHALL represent an action library as ordered action sets; each set
SHALL contain ordered actions, and each action SHALL contain ordered steps. A set
SHALL carry a Unicode name and an expanded state. An action SHALL carry a Unicode
name, an optional function key (F1–F12, with 0 meaning none) with its Shift and
Ctrl/Command modifiers, a button color, and an expanded state. Imported
function-key values outside F1–F12 SHALL be preserved and SHALL NOT be offered by
the assignment UI. A step SHALL carry
an expanded flag, an enabled flag, a with-dialog flag, a recorded dialog-options
value (0–4), and a display name. Step order SHALL be significant and SHALL be
preserved across save and load. Dialog options SHALL be interpreted as 0
optional (the with-dialog flag is user-editable), 1 required (always on), 2 none
(always off), 3 specific (shown off and not editable, but playback opens the
command dialog), and 4 stop/continue (written as 0).

#### Scenario: Nested structure round-trips [ae_model_roundtrip]

- **WHEN** a set containing actions and steps is saved and loaded again
- **THEN** the set, action, and step order, names, flags, function keys, and colors are unchanged

#### Scenario: Empty structures are valid [ae_model_empty]

- **WHEN** a set or action has no children
- **THEN** it loads, saves, and plays as a no-op success without creating a history state

### Requirement: Library load failure

A failed library load SHALL leave the in-memory library unchanged and SHALL
report a named error with the source and the failing offset when available.

#### Scenario: Failed load keeps the library [ae_load_failure_keeps_library]

- **WHEN** loading a malformed action file fails
- **THEN** the in-memory library is unchanged and the error names the source and offset

### Requirement: Records only recordable commands

While recording is active, the system SHALL append every recordable executed
command as a step containing the command identity and the parameter values in
effect at execution time. A parameterless command SHALL append a step with no
parameters. A handler MAY report its own step with the confirmed parameter
values; a recordable catalogue command executed through the command bus whose
handler does not report a step SHALL be appended when it completes, except that
a command whose modal dialog was cancelled SHALL NOT be appended. Commands whose
recording completes asynchronously (file open/save, modal tool sessions) SHALL
report their step on completion. A command that is not recordable SHALL NOT be
appended. The system SHALL classify every implemented catalogue command that is
recordable and every recordable Brush/Pencil tool stroke as Adobe-verified,
app-native, or non-recordable, and a coverage check SHALL fail when any such
executable has no classification. Native tool-specific strokes and mask strokes
are outside this release's recording surface. A refused or failed command SHALL
NOT be appended.

#### Scenario: Dialog values are recorded [ae_record_dialog]

- **WHEN** a recorded dialog command is confirmed with changed values
- **THEN** one step is appended with those values, and playback can reuse them

#### Scenario: Parameterless command records an empty step [ae_record_empty]

- **WHEN** a recordable parameterless command executes while recording
- **THEN** one step with no parameters is appended

#### Scenario: Non-recordable command is never recorded [ae_record_excluded]

- **WHEN** a command classified non-recordable executes while recording
- **THEN** no step is appended and the recording continues

#### Scenario: Unclassified command fails coverage [ae_record_coverage]

- **WHEN** an implemented command has no recordable/app-native/non-recordable classification
- **THEN** the coverage check fails and names the command

#### Scenario: UI commands are recorded automatically [ae_record_ui_command]

- **WHEN** recording is active and the user runs a recordable menu command through the command bus, such as Select All or New Layer
- **THEN** one command step is appended; a cancelled modal dialog appends nothing, and New Layer records the confirmed layer options

#### Scenario: Crop tool records and replays [ae_crop_record_replay]

- **WHEN** recording is active and the user commits a Crop tool box, then plays the action on another document
- **THEN** one `image.crop` step carries the crop rectangle and options and playback crops the document to the same rectangle

### Requirement: Recording lifecycle

Recording SHALL begin at the selected action or step insertion point. With a
non-empty set selected, recording SHALL append to the last action in that set;
with an empty set or no selection, recording SHALL be refused with a named
diagnostic rather than invent a target. Recording SHALL be stoppable without
discarding already-recorded steps, and SHALL be resumable from the same
insertion point. The system SHALL expose the recording state to the panel. A
command that is refused or that fails SHALL NOT append a step. Recording and
playback SHALL be mutually exclusive.

#### Scenario: Start, stop, and resume [ae_record_lifecycle]

- **WHEN** recording is started, a step is recorded, recording is stopped, and recording is started again
- **THEN** the first step is retained and the next step is appended after it

#### Scenario: Refused command is not captured [ae_record_refused]

- **WHEN** a recordable command is refused by the engine while recording
- **THEN** no step is appended and the document and action are unchanged

### Requirement: Playback semantics

Playback SHALL execute enabled steps in order from the selected action, from a
selected step to the end, or as a single selected step. A selected set SHALL
play its included actions in order; this whole-set behavior is an explicit app
decision because CS6 Help does not document it. Disabled steps SHALL be skipped.
Dialog options 0 SHALL use the with-dialog flag (on pauses, off uses recorded
values); 1 SHALL always pause; 2 SHALL never pause; 3 SHALL open the command
dialog even though its modal control is off; 4 SHALL behave as 0. Playback SHALL
honor Accelerated, Step By Step, and Pause N Seconds speeds. A Stop step SHALL
show its message and, when allow-continue is set, SHALL offer Continue. An Insert
Menu Item step SHALL execute the referenced command and SHALL pause if that
command opens a dialog. An Insert Path step SHALL set the document's work path and
SHALL be stored as an app-native step. A Play step SHALL play the referenced
action, and recursion SHALL be limited to 64 nested Play/Conditional invocations.
A Conditional step SHALL evaluate its condition and play exactly one branch. Cancellation SHALL stop after the
current step and leave completed steps applied. An error SHALL stop playback and
report the failing step; this release does not continue after an error. Only one
playback SHALL run at a time.

#### Scenario: Playback order and exclusion [ae_play_order]

- **WHEN** an action contains three enabled steps and one disabled step between them
- **THEN** the three enabled steps execute in order and the disabled step is skipped

#### Scenario: A selected set plays in order [ap_play_set]

- **WHEN** a set is selected and Play is used
- **THEN** its included actions play in library order

#### Scenario: Modal pause uses entered values [ae_play_modal]

- **WHEN** a step has dialog state on and the user confirms changed values
- **THEN** playback pauses at that step and the command uses the entered values

#### Scenario: Dialog-off uses recorded values [ae_play_recorded]

- **WHEN** a step has dialog state off
- **THEN** the command executes with its recorded values without opening UI

#### Scenario: Specific dialog options still open the dialog [ae_play_specific]

- **WHEN** a step has dialog options 3 (specific) and its modal control is shown off
- **THEN** playback still opens the command's dialog and waits for input

#### Scenario: Step By Step redraws between steps [ae_play_stepwise]

- **WHEN** playback speed is Step By Step
- **THEN** the document is redrawn after each step before the next step starts

#### Scenario: Stop step honours Allow Continue [ae_play_stop]

- **WHEN** playback reaches a Stop step whose allow-continue flag is set
- **THEN** the message is shown with a Continue control, and playback resumes when it is used

#### Scenario: Insert Menu Item executes its command [ae_play_menu_item]

- **WHEN** playback reaches an Insert Menu Item step
- **THEN** the referenced menu command executes and the action pauses if its dialog opens

#### Scenario: Insert Path sets the work path [ae_play_path]

- **WHEN** playback reaches an Insert Path step
- **THEN** the document's work path becomes the recorded path

#### Scenario: Play recursion is bounded [ae_play_recursion]

- **WHEN** action A plays action B and action B plays action A
- **THEN** playback aborts within the documented depth limit and reports a recursion error

#### Scenario: Cancellation keeps completed steps [ae_play_cancel]

- **WHEN** playback is cancelled after two successful steps
- **THEN** those two steps remain applied and their history states remain

#### Scenario: A failing step stops playback [ae_play_error]

- **WHEN** a step fails because its target or document mode is invalid
- **THEN** playback stops, reports the failing step, and does not execute later steps, with no continue-on-error path

### Requirement: Unsupported steps are named

The system SHALL preserve an event whose command identity is not supported and
SHALL report a named diagnostic if playback reaches it. It SHALL NOT silently
skip the step, silently substitute a different command, or claim the event
played.

#### Scenario: Unsupported event reports at playback [ae_unsupported_play]

- **WHEN** playback reaches an event whose command identity is not supported
- **THEN** playback stops with a diagnostic naming the event and the step index

### Requirement: Function keys

An action may own a function key F1–F12 with optional Shift and Ctrl/Command
modifiers. At most one action SHALL own a given combination. While an action owns
a combination, pressing it SHALL play that action and SHALL take precedence over a
command with the same shortcut. Clearing the key or deleting the action SHALL
restore the command shortcut. On Windows the system SHALL refuse F1 and
Ctrl+F4/Ctrl+F6; the platform check SHALL be injectable for tests. The
keyboard-shortcuts editor is not required to list action keys; a shadowed
command keeps its stored binding.

#### Scenario: Action beats a command shortcut [ae_key_precedence]

- **WHEN** an action and a menu command share a function-key combination
- **THEN** pressing the combination plays the action and does not run the command

#### Scenario: Duplicate action keys are refused [ae_key_unique]

- **WHEN** the user assigns a combination already owned by another action
- **THEN** the assignment is refused and the existing owner keeps the key

#### Scenario: Removing the action restores the command [ae_key_restore]

- **WHEN** an action that shadowed a command shortcut is deleted
- **THEN** the command's shortcut works again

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

### Requirement: Tool-stroke recording extension

Allow Tool Recording SHALL default on; a session that persisted the earlier off
default SHALL migrate to on once. When Allow Tool Recording is on, the system
SHALL record a completed Brush, Pencil, Color Replacement, Mixer Brush, Clone
Stamp, Pattern Stamp, History Brush, Art History Brush, Eraser, Background
Eraser, Blur, Sharpen, Smudge, Dodge, Burn, or Sponge stroke as one step
containing the tool identity, its shared settings and tool-specific options at
stroke start, and the ordered input samples. Playback SHALL replay that stroke
through the same tool engine with the recorded options. Mask strokes and other
native tool-specific strokes are outside this requirement and SHALL be refused
with a named diagnostic until their replay paths land. The step SHALL be
app-native and SHALL NOT be represented as an Adobe-compatible `.atn` step. The
sample count and payload size SHALL be bounded; a stroke over the bound SHALL be
refused with a named diagnostic and SHALL NOT corrupt the action. The app-native
payload SHALL carry a format version.

#### Scenario: Brush stroke replays [ae_tool_replay]

- **WHEN** a brush stroke is recorded with Allow Tool Recording on and the action is played
- **THEN** the same stroke geometry is painted and one tool history state is recorded

#### Scenario: Tool settings are captured [ae_tool_settings]

- **WHEN** a Brush stroke is recorded with non-default tool settings
- **THEN** playback uses the settings captured at stroke start, not the current ones

#### Scenario: Tool recording can be turned off [ae_tool_off]

- **WHEN** an action is recorded with Allow Tool Recording off
- **THEN** tool strokes are not appended as steps

#### Scenario: Tool recording defaults on [ae_tool_default]

- **WHEN** a fresh session or an older session that saved the off default records a Brush stroke
- **THEN** Allow Tool Recording is on and the stroke is appended as one tool step

#### Scenario: Retouch tool stroke replays [ae_retouch_tool_replay]

- **WHEN** a Blur stroke is recorded with Allow Tool Recording on and the action is played on a document with the same image
- **THEN** the same stroke geometry and blur options are applied and the resulting pixels match the recorded stroke

#### Scenario: Paint, stamp, and eraser strokes replay [ae_paint_tool_replay]

- **WHEN** a Color Replacement, Mixer Brush, Clone Stamp, Pattern Stamp, History Brush, Art History Brush, Eraser, or Background Eraser stroke is recorded and the action is played on a document with the same image
- **THEN** one tool-stroke step captures its tool options and samples and playback reproduces the resulting pixels

#### Scenario: An oversized stroke is refused [ae_tool_limit]

- **WHEN** a recorded stroke exceeds the sample or payload bound
- **THEN** the step is refused with a named diagnostic and the action is unchanged

### Requirement: Toolbar tool commands record and replay

When Allow Tool Recording is on, the system SHALL record completed toolbar
actions that are not paint strokes as app-native command steps carrying the
values that produced them: Gradient (`tool.gradient`), Paint Bucket
(`tool.paintBucket`), Magic Eraser (`tool.magicEraser`), Move (`tool.move`),
the marquee tools (`tool.marquee`), the lasso tools (`tool.lasso`), Magic Wand
(`tool.magicWand`), Quick Selection (`tool.quickSelection`), Perspective Crop
(`tool.perspectiveCrop`), Spot Healing Brush (`tool.spotHealing`), Healing Brush
(`tool.healing`), Patch (`tool.patch`), Content-Aware Move
(`tool.contentAwareMove`), and Red Eye (`tool.redEye`). Playback SHALL apply the
same tool operation with the recorded parameters and SHALL create its normal
history or selection state. A cancelled or refused tool action SHALL NOT append
a step.

#### Scenario: Gradient and Paint Bucket record and replay [ae_fill_tool_record_replay]

- **WHEN** recording is active and the user draws a Gradient or fills with the Paint Bucket, then plays the action on another document
- **THEN** one `tool.gradient` or `tool.paintBucket` step carries the tool options and playback reproduces the same pixels

#### Scenario: Selection and Move record and replay [ae_selection_move_record_replay]

- **WHEN** recording is active and the user makes a marquee, lasso, Magic Wand, or Quick Selection selection, or moves a layer, then plays the action
- **THEN** one tool command step carries the selection or move geometry and playback recreates the same selection or layer position

#### Scenario: Healing and crop tool commands record and replay [ae_healing_crop_record_replay]

- **WHEN** recording is active and the user commits Perspective Crop, Magic Eraser, Spot Healing, Healing Brush, Patch, Content-Aware Move, or Red Eye, then plays the action
- **THEN** one tool command step carries the recorded geometry and options and playback applies the same edit

### Requirement: Conditional steps extension

The system SHALL support Insert Conditional as a Kooka Pictura extension with a
document condition, a Then action, and an Else action. The first release SHALL
support the conditions document is square, document mode is a selected mode, and
document has a selection; the condition set is an extension and is listed in the
panel dialog. Both branches SHALL name actions in the same set as the action
containing the conditional; at least one branch SHALL be non-empty, and both
empty SHALL be refused at insert and playback. Evaluation SHALL use the active
document; with no active document playback SHALL stop with a named diagnostic.
Conditional and Play chains SHALL share the 64-invocation depth limit. Moving
or deleting an action that is referenced by a conditional SHALL be refused when
it would leave the conditional's same-set invariant unsatisfied or leave a
dangling reference.

#### Scenario: The matching branch plays [ae_conditional_branch]

- **WHEN** a conditional step's condition is true for the active document
- **THEN** only the Then action plays; when it is false only the Else action plays

#### Scenario: Both branches empty is refused [ae_conditional_invalid]

- **WHEN** both Then and Else are None
- **THEN** the dialog refuses the step and no conditional step is inserted

#### Scenario: A stored both-empty conditional fails playback [ae_conditional_invalid_play]

- **WHEN** a loaded conditional step has both Then and Else None
- **THEN** playback stops with a named error and no branch plays

#### Scenario: Actions must share the set [ae_conditional_same_set]

- **WHEN** a Then or Else action belongs to a different set than the action containing the conditional
- **THEN** the dialog refuses the selection

#### Scenario: A referenced action cannot leave the set [ae_conditional_move_guard]

- **WHEN** moving or deleting an action referenced by a conditional would break the same-set invariant or leave a dangling reference
- **THEN** the library refuses the operation and the conditional remains valid

#### Scenario: Conditional needs an active document [ae_conditional_no_document]

- **WHEN** a conditional step is played with no active document
- **THEN** playback stops with a named diagnostic and no branch plays

#### Scenario: Conditional recursion is bounded [ae_conditional_recursion]

- **WHEN** conditional actions form a cycle
- **THEN** playback aborts within the documented depth limit and reports an error

### Requirement: Playback history

Each command played by an action SHALL create its normal document history state.
A played action SHALL NOT be presented as one undo state by default, matching
Photoshop CS6. Cancelling playback SHALL leave completed commands and their
history states intact.

#### Scenario: Per-command history [ae_history_per_command]

- **WHEN** an action with two mutating steps plays successfully
- **THEN** the document history contains two states, one per step

#### Scenario: No single action undo [ae_history_no_group]

- **WHEN** an action with multiple steps finishes
- **THEN** no single history state represents the whole action by default

### Requirement: Open steps

`File > Open` SHALL be a recordable, Adobe-verified command (`file.open`, event
`Opn `) whose step carries the opened file's absolute path as the `path`
parameter (descriptor key `null`). Opening a document through `File > Open` or
`Open Recent` while recording SHALL append one Open step after the document has
opened successfully; a cancelled or failed open SHALL NOT append a step. Playing
an Open step SHALL open the recorded path without the open-options dialogs,
wait for the open to finish, and make the opened document active; a missing or
unreadable file SHALL fail the step. An Open step SHALL round-trip through
`.atn` write and read with its path unchanged.

#### Scenario: Opening a file while recording appends an Open step [ae_open_record]
- **WHEN** recording is active and `a.png` is opened through `File > Open`
- **THEN** one `file.open` step whose `path` is the absolute path of `a.png` is appended

#### Scenario: Playing an Open step opens the file [ae_open_replay]
- **WHEN** an action containing an Open step for `a.png` is played
- **THEN** `a.png` opens as the active document before the next step runs

#### Scenario: A missing file fails the Open step [ae_open_missing]
- **WHEN** an Open step's recorded path no longer exists
- **THEN** playback stops and reports the Open step as failed

#### Scenario: An Open step round-trips through .atn [ae_open_atn]
- **WHEN** a set holding an Open step is written to `.atn` and read back
- **THEN** the step is `file.open` with the same `path`

### Requirement: Save As steps carry their format options

A `Save As` step recorded from a save in a format with an options dialog (JPEG,
PNG, BMP, TIFF, GIF, Photoshop EPS, DCS, Photoshop Raw, Targa, Cineon) SHALL
carry the options confirmed in that dialog as an `options` parameter, an object
with that format's fields. Playing a Save As step that carries `options` SHALL
save with those options and SHALL NOT change the session's remembered options
for the format. A Save As step without `options` (recorded before this change,
or in a format without an options dialog) SHALL save with the remembered
options. `options` SHALL round-trip through `.atn` write and read. PDF Save As
steps keep the remembered PDF settings in this release.

#### Scenario: Save As records the confirmed options [ae_saveas_record]
- **WHEN** recording is active and the document is saved as JPEG with quality 4
- **THEN** the appended Save As step's `options` holds quality 4

#### Scenario: Playback uses the step's options [ae_saveas_replay]
- **WHEN** the remembered JPEG quality is 12 and a Save As step carrying quality 4 is played
- **THEN** the written JPEG is encoded at quality 4 and the remembered quality stays 12

#### Scenario: A step without options uses the remembered options [ae_saveas_legacy]
- **WHEN** a Save As step with no `options` parameter is played
- **THEN** the file is written with the remembered options for its format

#### Scenario: Save As options round-trip through .atn [ae_saveas_atn]
- **WHEN** a set holding a Save As step with `options` is written to `.atn` and read back
- **THEN** the step carries equal `options`

### Requirement: Suppressed-dialog playback

The system SHALL support a suppressed-dialog playback mode, used by Batch, in
which every command step executes with its recorded values and opens no dialog,
whatever its dialog options. In this mode a Stop step whose allow-continue flag
is set SHALL continue without showing its message, and a Stop step without
allow-continue SHALL fail the playback with its message. Treating Stop steps
this way is an inferred app decision, because CS6 Help documents only that
batch steps use recorded values.

#### Scenario: Modal steps run with recorded values [ae_play_suppressed]
- **WHEN** a step whose dialog state is on is played in suppressed-dialog mode
- **THEN** the command executes with its recorded values and no dialog opens

#### Scenario: Stop steps do not wait in suppressed mode [ae_play_suppressed_stop]
- **WHEN** suppressed-dialog playback reaches a Stop step with allow-continue set, and then a Stop step without it
- **THEN** the first continues without a message and the second fails the playback with its message

### Requirement: Default Vignette action plays out of the box

The compiled-in `Default Actions` set SHALL include a `Vignette (selection)`
action that replays without manual setup on the active document. It SHALL make a
full-document history snapshot of the current history state, feather the active
selection by 5 pixels, run Layer Via Copy, show only the current layer (With
Toggle Others), create a new layer, fill that new layer across the full canvas
with white at 100% opacity in Normal mode (ignoring the active selection), and
move the new layer to the previous layer (one step down). All seven steps SHALL
be app-native commands with dialog replay off; a document with no active
selection SHALL fail playback with a named error and leave the layer stack
unchanged. The action SHALL be independently authored and SHALL NOT claim Adobe
`.atn` preset provenance.

#### Scenario: Vignette replays with a selection [ae_default_vignette_play]

- **WHEN** Vignette (selection) is played on a document with an active selection
- **THEN** it creates the history snapshot, feathers the selection, copies the
  selection to a new layer, isolates that layer, creates a white layer across
  the full canvas, moves the white layer below the copied layer, and finishes
  without an error

#### Scenario: Vignette refuses without a selection [ae_default_vignette_selection]

- **WHEN** Vignette (selection) is played on a document with no active selection
- **THEN** playback stops with a named error and the layer stack is unchanged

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

### Requirement: Fill layer creation records and replays

The system SHALL record the confirmed options of a fill layer created through
`Layer > New Fill Layer > Solid Color…`, `Gradient…`, or `Pattern…` as one
command step carrying the kind, content payload, name, color label, blend mode,
opacity, and clipping. Playback SHALL create the fill layer with those recorded
values. A persisted step with empty parameters SHALL still replay using the
current foreground color for Solid Color, the default gradient for Gradient, and
the first available pattern for Pattern. A cancelled fill dialog SHALL append no
step.

#### Scenario: Solid Color fill records and replays [ae_fill_layer_record_replay]

- **WHEN** recording is active and the user confirms Solid Color fill with a color, then plays the action on a new document
- **THEN** one `layer.new.fill.solidColor` step carries `kind: solid-color` and the color payload, and playback creates the same colored fill layer

#### Scenario: Legacy empty fill step still replays [ae_fill_layer_legacy]

- **WHEN** an existing `layer.new.fill.solidColor` step has no recorded parameters and is played
- **THEN** playback creates a solid fill layer with the current foreground color instead of failing

### Requirement: Layer property edits record and replay

The system SHALL record Layers-panel property edits as command steps while
recording is active: blend mode (`layer.blend.mode`), opacity (`layer.opacity`),
fill (`layer.fill`), visibility (`layer.visibility`), rename (`layer.rename`),
color label (`layer.colorLabel`), and lock (`layer.lock`). Playback SHALL apply
the recorded values to the selected or active layer. Layer link/unlink, move
up/down, arrange front/forward/backward/back, and delete hidden layers SHALL
also replay from their recorded steps.

#### Scenario: Layer properties record and replay [ae_layer_properties_record_replay]

- **WHEN** recording is active and the user changes a layer's blend mode, opacity, fill, lock, visibility, and name in the Layers panel, then plays the action on a new document
- **THEN** each edit appends one step with its value and playback restores the same blend mode, opacity, fill, lock, visibility, and name

### Requirement: Adjustment layer creation records and replays

The system SHALL record adjustment-layer creation from the Adjustments panel,
Layers panel menu, and Layer > New Adjustment Layer menu with the kind and
confirmed New Layer options. Playback SHALL create an adjustment layer of the
same kind with those options.

#### Scenario: Adjustment layer records and replays [ae_adjustment_layer_record_replay]

- **WHEN** recording is active and the user creates an Invert adjustment layer from the Layers panel, then plays the action on a new document
- **THEN** one `layer.new.adjustment` step records `kind: invert` and playback creates the Invert adjustment layer

### Requirement: Type layer creation records and replays

When recording is active, the system SHALL record a committed Type-tool layer as
one `type.new.layer` app-native command step carrying the text, font, placement
setting, character attributes, and paragraph attributes. The system SHALL record
a committed Type Mask tool result as one `type.new.mask` step carrying the same
type settings and the selection combine mode. Playing the step SHALL create the
same type layer or merge the same mask into the selection. A cancelled or blank
type session SHALL NOT append a step.

#### Scenario: A new type layer records and replays [ae_type_layer_record_replay]

- **WHEN** recording is active and the user commits a Type-tool layer with text, then plays the action on a new document
- **THEN** one `type.new.layer` step carries the text and type settings and playback creates the type layer with the same text and attributes

#### Scenario: A type mask records and replays [ae_type_mask_record_replay]

- **WHEN** recording is active and the user commits a Type Mask tool result, then plays the action on a new document
- **THEN** one `type.new.mask` step carries the type settings and combine mode and playback produces the same selection coverage

### Requirement: Type layer edits record and replay

When recording is active, the system SHALL record a successful edit to an
existing type layer from the Type tool, options bar, Character panel, Paragraph
panel, or Layers row type menu as one `type.edit.layer` app-native command step
carrying the complete type settings. Playing the step SHALL apply those settings
to the current type layer.

#### Scenario: Editing type records and replays [ae_type_layer_edit_record_replay]

- **WHEN** recording is active and the user changes a type layer's text or character attributes, then plays the action on a document with a type layer current
- **THEN** one `type.edit.layer` step carries the resulting type settings and playback applies them to the current type layer

### Requirement: Type actions record and replay

When recording is active, the system SHALL record Type-menu commands, Dynamic
Text, Warp Text, Load Default Type Styles, Find And Replace Text, and type style
operations with the values that produced them and SHALL replay them through the
type bridge. A cancelled dialog SHALL append no step. Type preference and
browser commands SHALL NOT be recorded.

#### Scenario: Type menu and Dynamic Text actions record and replay [ae_type_actions_record_replay]

- **WHEN** recording is active and the user converts point text to paragraph text or changes Dynamic Text, then plays the action on a document with a type layer current
- **THEN** the recorded command steps replay the conversion and Dynamic Text shape

#### Scenario: Warp Text and Find And Replace record and replay [ae_type_dialog_actions_record_replay]

- **WHEN** recording is active and the user confirms Warp Text or Find And Replace Text, then plays the action on a document with matching type
- **THEN** the recorded steps replay the warp settings and text replacement

#### Scenario: Type style operations record and replay [ae_type_style_record_replay]

- **WHEN** recording is active and the user creates, edits, applies, or deletes a type style, then plays the action
- **THEN** the recorded style steps replay the same style changes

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

### Requirement: Default Cast Shadow action plays out of the box

The compiled-in `Default Actions` set SHALL include a `Cast Shadow (type)`
action that replays without manual setup on the active document. It SHALL make
a full-document history snapshot, convert to RGB color mode, rasterize the
current type layer, duplicate the current layer as "Shadow", transform the
copy by flipping vertically and scaling its height to 55.1% anchored on the
bottom side with zero translation and the recorded 0%/0.3% distort, fill it
with gray at 100% opacity in Normal mode while preserving transparency, apply
Gaussian Blur with Photoshop's Radius 2.8 softness (the engine's σ 2.8, while
the step displays `Radius: 2.8`), set its blend mode to Multiply, and set its
opacity to 75%. All steps SHALL be app-native commands with dialog replay off;
the action SHALL finish without an error and leave the original layer rasterized
below the "Shadow" layer. The action SHALL be independently authored and SHALL
NOT claim Adobe `.atn` preset provenance.

#### Scenario: Cast Shadow replays on a type layer [ae_default_cast_shadow_play]

- **WHEN** Cast Shadow (type) is played on a document with a current type layer
- **THEN** the type layer is rasterized, a "Shadow" layer with Multiply at 75%
  sits above it containing the flipped, scaled, gray, softly blurred shadow
  below the text, and playback finishes without an error

### Requirement: Default Water Reflection action plays out of the box

The compiled-in `Default Actions` set SHALL include a `Water Reflection (type)`
action that replays without manual setup on the active document. It SHALL make
a snapshot, convert the document to RGB while rasterizing the current type
layer, duplicate the layer as "reflection", transform the copy with the side
center pivot at height -59.1% and distort 0%, 0.2%, apply Ripple (amount 351,
Small size), apply Motion Blur (angle 0, distance 15), apply Hue/Saturation
(without colorize, hue 0, saturation -20, lightness 0), and set the current
layer's opacity to 65%. All steps SHALL replay without dialogs; the action
SHALL finish without an error, leave the reflection layer above the rasterized
original layer, and the Hue/Saturation replay SHALL apply the recorded master
adjustment. The action SHALL be independently authored and SHALL NOT claim
Adobe `.atn` preset provenance.

#### Scenario: Water Reflection replays on a type layer [ae_default_water_reflection_play]

- **WHEN** Water Reflection (type) is played on an RGB document with a type
  layer
- **THEN** the type layer is rasterized, a "reflection" copy is flipped and
  shrunk below it, Ripple, Motion Blur, and Hue/Saturation replay, the
  reflection is set to 65% opacity, and playback finishes without an error

### Requirement: Default Custom RGB to Grayscale action plays out of the box

The compiled-in `Default Actions` set SHALL include a `Custom RGB to Grayscale`
action that replays without manual setup on the active RGB document. It SHALL
make a snapshot, apply a monochrome Channel Mixer using the recorded Red 24,
Green 68, and Blue 8 weights with the black output, and convert the document
to Grayscale mode. All steps SHALL replay without dialogs; the action SHALL
finish without an error and leave the document in Grayscale mode with the
weighted neutral pixels. The action SHALL be independently authored and SHALL
NOT claim Adobe `.atn` preset provenance.

#### Scenario: Custom RGB to Grayscale replays on an RGB document [ae_default_custom_rgb_to_grayscale_play]

- **WHEN** Custom RGB to Grayscale is played on an RGB document
- **THEN** Channel Mixer applies the recorded monochrome 24/68/8 mix, Convert Mode switches the document to Grayscale, and playback finishes without an error

### Requirement: Default Molten Lead action plays out of the box

The compiled-in `Default Actions` set SHALL include a `Molten Lead` action
that replays without manual setup on the active RGB document. It SHALL make a
full-document history snapshot of the current history state, convert the
document to RGB mode, reset the swatches, create a new layer, fill it with 50%
gray at 100% opacity in Normal mode, apply Clouds, Find Edges, Levels with the
composite channel input black 223 and input white 255, Curves with the
composite channel points 0,0 / 173,233 / 255,255, Invert, Plaster with Image
Balance 8, Smoothness 8, and Light Direction Left, and Unsharp Mask with
Radius 1, Amount 450, and Threshold 21. All twelve steps SHALL replay without
dialogs and finish without an error. The action SHALL be independently
authored and SHALL NOT claim Adobe `.atn` preset provenance.

#### Scenario: Molten Lead replays on an RGB document [ae_default_molten_lead_play]

- **WHEN** Molten Lead is played on an RGB document
- **THEN** the snapshot, RGB conversion, swatches reset, new gray layer, Clouds, Find Edges, Levels, Curves, Invert, Plaster, and Unsharp Mask steps replay and playback finishes without an error

### Requirement: Default Sepia Toning action plays out of the box

The compiled-in `Default Actions` set SHALL include a `Sepia Toning (layer)`
action that replays without manual setup on the active RGB document. It SHALL
make a full-document history snapshot of the current history state, create a
new layer, merge the visible layers into a new layer with the originals
preserved, desaturate that merged layer, and create a clipped Hue/Saturation
adjustment layer with Colorize on, Hue 30, Saturation 25, and Lightness 0. All
five steps SHALL replay without dialogs and finish without an error, leaving a
warm sepia-toned composite. The action SHALL be independently authored and
SHALL NOT claim Adobe `.atn` preset provenance.

#### Scenario: Sepia Toning replays on an RGB document [ae_default_sepia_toning_play]

- **WHEN** Sepia Toning (layer) is played on an RGB document
- **THEN** the snapshot, new layer, duplicate merge visible, Desaturate, and clipped colorized Hue/Saturation adjustment layer replay and playback finishes without an error

### Requirement: Default Quadrant Colors action plays out of the box

The compiled-in `Default Actions` set SHALL include a `Quadrant Colors` action
that replays without manual setup on the active RGB document. It SHALL make a
full-document history snapshot of the current history state, convert the
document to RGB mode, duplicate the current layer, desaturate it, apply Levels
with composite gamma 1.1, apply Curves with composite points 0,0 / 37,30 /
223,230 / 255,255, then set four rectangular percentage selections covering
the four quadrants and apply a Color Balance with Preserve Luminosity in each:
top-left midtones 35/-35/-35, top-right midtones -30/20/-30, bottom-left
midtones -35/0/20, and bottom-right midtones 3/0/-65, with zero shadow and
highlight levels. It SHALL clear the selection at the end. All fifteen steps
SHALL replay without dialogs and finish without an error, leaving a four-tint
quadrant composite. The action SHALL be independently authored and SHALL NOT
claim Adobe `.atn` preset provenance.

#### Scenario: Quadrant Colors replays on an RGB document [ae_default_quadrant_colors_play]

- **WHEN** Quadrant Colors is played on an RGB document
- **THEN** the snapshot, RGB conversion, layer duplicate, Desaturate, Levels gamma, Curves points, four rectangle selections and Color Balance steps, and the final deselect replay and playback finishes without an error

### Requirement: Default Save as Photoshop PDF action opens the save dialog

The compiled-in `Default Actions` set SHALL include a `Save as Photoshop PDF`
action that opens a save dialog on the active document. Its single `Save` step
SHALL be a `file.saveAs` command with dialog replay required and the recorded
PDF settings: As Photoshop PDF, Preset High Quality Print, the description
"Use these settings to create PDF documents for quality printing.",
Downsample Size 300 per inch, Downsample Threshold 450 per inch, Compression
Type 7, Registry Name empty, and With Lower Case. Playback SHALL open the Save
As dialog with the `Photoshop PDF (*.PDF *.PDP)` filter selected; when a path
is confirmed it SHALL open the Save Adobe PDF dialog seeded with the High
Quality Print preset and those action settings, and write the PDF to the
chosen path (adding the `.pdf` suffix when omitted). Cancelling the save dialog
SHALL open no PDF dialog, write no file, and stop playback with an error. The
action SHALL be independently authored and SHALL NOT claim Adobe `.atn` preset
provenance.

#### Scenario: Save as Photoshop PDF opens the save dialog [ae_default_save_as_photoshop_pdf_play]

- **WHEN** Save as Photoshop PDF is played on a document and the user accepts a
  destination path and the Save Adobe PDF dialog
- **THEN** the Save As dialog offers Photoshop PDF with that filter selected,
  the Save Adobe PDF dialog opens seeded with High Quality Print and the
  action's description, downsampling, compression, and registry name settings,
  a PDF is written at the chosen path, and playback finishes without an error

#### Scenario: Cancelling the Save as Photoshop PDF save dialog stops playback [ae_default_save_as_photoshop_pdf_cancel]

- **WHEN** Save as Photoshop PDF is played and the user cancels the Save As
  dialog
- **THEN** the Save Adobe PDF dialog does not open, no file is written, and
  playback finishes with an error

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

### Requirement: Move steps cover every selected layer

A recorded Move drag (`tool.move`) of several selected layers SHALL carry the
paths of all layers that were selected at the press, and the anchor layer; a drag
that moves only the anchor layer or its unlinked mask SHALL carry the anchor
alone. Playback SHALL select the recorded layers and SHALL move them, or
duplicate them and move the copies, in one history state, even while a layer
mask is the edit target. When the document lacks one of the recorded layers, the
step SHALL fail and SHALL leave the document and the layer selection unchanged.
A step that carries only the anchor layer SHALL replay on that layer alone.

#### Scenario: A multi-layer move replays on every layer [ae_move_multi_replay]

- **WHEN** a Move drag of two selected layers is recorded, undone, and the action is played with another layer selected
- **THEN** both layers move by the recorded offset in one history state, both are selected, and no other layer moves

#### Scenario: A multi-layer Alt-drag replays as duplicates [ae_move_multi_duplicate_replay]

- **WHEN** an Alt-drag of two selected layers is recorded, undone, and the action is played
- **THEN** both layers are duplicated, the copies sit at the recorded offset, and the originals stay in place

#### Scenario: A step with the anchor alone replays on one layer [ae_move_single_path_replay]

- **WHEN** a step that carries only the anchor layer is played while several layers are selected
- **THEN** only the anchor layer moves

#### Scenario: A missing layer fails the step [ae_move_missing_layer]

- **WHEN** a multi-layer step is played on a document that lacks one of the recorded layers
- **THEN** playback stops with an error, and the document and the selected layers are unchanged

#### Scenario: A mask edit target does not take the move [ae_move_multi_mask_target]

- **WHEN** a multi-layer step is played while the anchor layer's unlinked mask is the edit target
- **THEN** every recorded layer moves

#### Scenario: A mask drag records its layer alone [ae_move_mask_drag]

- **WHEN** an unlinked mask is dragged with the Move tool while several layers are selected
- **THEN** the step carries the anchor layer and no list of layers

#### Scenario: The panel lists the layers of a step [ae_move_step_label]

- **WHEN** a multi-layer Move step is expanded in the Actions panel
- **THEN** its layers are shown as a comma-separated list

### Requirement: Qt-free Actions panel engine

The system SHALL expose library mutations, function-key ownership, recording and playback state, palette operations and ordered panel rows through pictura-script without Qt. The bridge SHALL preserve the existing invokables and change notifications.

#### Scenario: Library edits and shortcut ownership [ae_panel_edits]

- **WHEN** actions and steps are edited across sets and a reserved or occupied shortcut is requested
- **THEN** the resulting step order and shortcut owner remain available and invalid edits report failure

#### Scenario: Recording and playback transitions [ae_panel_sessions]

- **WHEN** recording reserves a command and playback later encounters a resumable stop
- **THEN** playback waits for reservation resolution and the playback cursor distinguishes stops, waiting, continuation and completion

#### Scenario: Tree snapshots and facts [ae_panel_rows]

- **WHEN** the panel requests a snapshot containing conditional and disabled steps
- **THEN** ordered rows preserve node IDs, parent references, state summaries and branch targets, and branch selection follows document facts

#### Scenario: Restore a palette [ae_panel_restore]

- **WHEN** a palette is loaded during a session or invalid bytes are appended
- **THEN** the session ends and failed appends report the source without changing the existing sets
