# ui/brush-preset-picker Specification

## Purpose
The brush tip button and preset picker in the options bar.

## Requirements

### Requirement: Brush tip button

Every brush tool's options bar SHALL show a tip button, drawn by the engine
with the brush size under it, in place of separate Size and Hardness fields,
and a click on it SHALL open the Brush Preset picker below it. The button SHALL
follow size and tip changes made elsewhere.

#### Scenario: Opening the picker from the Eraser

- **WHEN** the `brush_preset_picker` self-test clicks the Eraser bar's tip button
- **THEN** the picker is shown with the full default brush set

### Requirement: Brush Preset picker

The picker SHALL offer Size (1–5000 px) and Hardness (0–100 %), each as a number
box and a slider, over the controller every paint tool reads. The Size slider's
first half SHALL cover 1–100 px evenly and its second half SHALL climb
geometrically from 100 to 5000 px. A preset SHALL set the whole tip: size,
hardness, roundness, angle, spacing, dab dynamics, and the bristle toggle and
its Shape, Bristles, Length, Thickness, and Stiffness.

#### Scenario: The slider midpoint is 100 px

- **WHEN** the Size slider is set to the middle of its travel
- **THEN** the brush size is 100 px and the tip button reads 100

#### Scenario: A spatter preset paints scattered

- **WHEN** Spatter 24 is chosen and the Brush clicks once
- **THEN** the controller holds size 24, count 7, scatter 150 %, and paint lands well outside the 24 px tip

### Requirement: Additional brush presets

The default brush set SHALL include `2B Pencil` (8 px), `Airbrush Soft Round
50% flow` (45 px), `Non-Photo Blue Pencil` (4 px), and `Paintbrush Oval 45
pixels Multiply` (45 px) after the existing CS6 set. `2B Pencil` and `Non-Photo
Blue Pencil` SHALL be anti-aliased round tips that set the pen-tip preview
model; `2B Pencil` SHALL use 25 % hardness at 25 % spacing, so its 100 % flow
paints a ~7 px stroke with soft shoulders rather than a flat top, and
`Non-Photo Blue Pencil` SHALL use 0 % hardness at 20 % spacing, so it paints a
~3.5 px line; both pencils SHALL paint with a fixed, deterministic paper grain.
The grain SHALL form 2–3 px clumps with fine per-pixel variation. `2B Pencil`
SHALL use a 50 % grain that leaves roughly 75 % mean core coverage; `Non-Photo
Blue Pencil` SHALL use a 55 % grain that leaves roughly 72 % mean core
coverage. `Airbrush Soft Round 50% flow` SHALL be a soft round tip with 25 %
spacing, so its 50 % flow builds a light, soft stroke instead of a solid core;
`Paintbrush Oval 45 pixels Multiply` SHALL be a hard (100 %) oval tip at 50 %
roundness, tilted with its major axis up and to the right, at 5 % spacing, and
SHALL paint with Wet Edges. Selecting one of these four presets SHALL set its
tip — size, hardness, roundness, angle, spacing, dab dynamics, grain, Wet
Edges, and the pen-tip preview model — and its default paint settings:
foreground colour, Mode, Opacity, and Flow. `Non-Photo Blue Pencil` SHALL use
foreground `#73d6ff`; the other three SHALL use `#47484a`. `2B Pencil` and
`Non-Photo Blue Pencil` SHALL use Normal mode at 100 % opacity and 100 % flow;
`Airbrush Soft Round 50% flow` SHALL use Normal mode at 100 % opacity and 50 %
flow; `Paintbrush Oval 45 pixels Multiply` SHALL use Multiply mode at 35 %
opacity and 50 % flow. Selecting an existing CS6 preset SHALL still set only
its tip, including turning Wet Edges off, and SHALL NOT change the foreground
colour, Mode, Opacity, or Flow. The exact Photoshop tip data is not available;
the settings are approximated from the owner's reference and marked non-parity.

#### Scenario: The four additional presets are listed

- **WHEN** the Brush Preset picker is opened
- **THEN** the grid lists `2B Pencil`, `Airbrush Soft Round 50% flow`,
  `Non-Photo Blue Pencil`, and `Paintbrush Oval 45 pixels Multiply` after the
  existing presets

#### Scenario: The additional presets apply their paint settings

- **WHEN** each of the four additional presets is chosen after setting a
  different foreground colour, Mode, Opacity, and Flow
- **THEN** the preset's tip and its default colour, Mode, Opacity, and Flow are
  applied; `Non-Photo Blue Pencil` paints `#73d6ff`, the others `#47484a`, the
  pencils report 25 % / 0 % hardness and 50 % / 55 % grain, and `Paintbrush
  Oval 45 pixels Multiply` uses Multiply at 35 % opacity and 50 % flow

#### Scenario: The airbrush paints a light, soft stroke

- **WHEN** the Brush paints a stroke with `Airbrush Soft Round 50% flow`
- **THEN** the stroke's core stays below full opacity and is lighter than the
  same stroke at 10 % spacing

#### Scenario: A preset sets the tip only

- **WHEN** an existing CS6 preset is chosen after setting a non-default
  foreground colour, Mode, Opacity, and Flow
- **THEN** the tip changes and the foreground colour, Mode, Opacity, and Flow
  are unchanged

#### Scenario: The pencil presets set the pen-tip model

- **WHEN** `2B Pencil` or `Non-Photo Blue Pencil` is chosen
- **THEN** the pen-tip preview model is set; choosing another preset clears it

#### Scenario: The 2B Pencil paints a grainy stroke

- **WHEN** the Pencil tool paints a stroke with `2B Pencil`
- **THEN** the stroke's alpha is broken up by a fixed, clumpy paper grain; its
  mean core coverage is about 75 %, adjacent grain pixels cluster at 2–3 px,
  and the same stroke renders the same every time

#### Scenario: The Non-Photo Blue Pencil paints a mottled stroke

- **WHEN** the Pencil tool paints a stroke with `Non-Photo Blue Pencil`
- **THEN** the stroke's alpha is broken up by the same fixed paper grain; its
  mean core coverage is about 72 %, adjacent grain pixels cluster at 2–3 px,
  and the same stroke renders the same every time

#### Scenario: The oval preset paints a wet-edged stroke

- **WHEN** `Paintbrush Oval 45 pixels Multiply` is chosen
- **THEN** the Brush reports 45 px, 100 % hardness, 50 % roundness, −50°
  angle, 5 % spacing, and Wet Edges on, and choosing `Soft Round 5` afterwards
  turns Wet Edges off

#### Scenario: The 2B Pencil paints the reference profile

- **WHEN** the Brush paints a straight stroke with `2B Pencil`
- **THEN** each cross-section covers 6–8 px, integrates to 3.2–4.4 px of full
  coverage, and peaks at 0.70–0.88 on average

#### Scenario: The Non-Photo Blue Pencil paints the reference profile

- **WHEN** the Brush paints a straight stroke with `Non-Photo Blue Pencil`
- **THEN** each cross-section covers 2.5–4.5 px, integrates to 1.5–2.1 px of
  full coverage, and peaks at 0.64–0.84 on average

### Requirement: Bristle presets

The default brush set SHALL include `Bristle Round 30` and `Bristle Flat 40`
before the four issue-#731 presets. Both SHALL be bristle tips; `Bristle Round
30` SHALL use the Round shape and `Bristle Flat 40` the Flat shape, with
project-default Bristles, Length, Thickness, and Stiffness. The exact Photoshop
bristle preset data is unavailable, so these presets are approximations and are
marked non-parity. Selecting a preset that is not a bristle preset SHALL turn
the bristle toggle off.

#### Scenario: Bristle presets are listed and applied

- **WHEN** `Bristle Flat 40` is chosen
- **THEN** the controller reports a bristle tip, the Flat shape, 40 px, and
  the preset's Bristles, Length, Thickness, and Stiffness

#### Scenario: A round preset clears the bristle tip

- **WHEN** a bristle preset is chosen and then `Soft Round 5` is chosen
- **THEN** the controller reports a smooth tip

### Requirement: Brush size preview while the picker is open

Opening the Brush Preset picker SHALL show the brush-size outline on the active
canvas at the last image-space pointer position seen inside the canvas, falling
back to the canvas centre when no such position has been recorded. While the
picker is open, changing Size or Hardness SHALL refresh the outline from that
position even when the pointer is on the picker, and moving the pointer from the
canvas onto the picker SHALL NOT clear it. Closing the picker SHALL clear the
outline. The outline's diameter SHALL be the current brush size and SHALL stay
scaled by the canvas zoom.

#### Scenario: Opening shows the ring at the last canvas pointer position

- **WHEN** the Brush has hovered at an image position and the Brush Preset
  picker is opened
- **THEN** the canvas shows the brush outline at that image position with the
  current brush diameter

#### Scenario: Opening without a known pointer uses the canvas centre

- **WHEN** the Brush Preset picker is opened before the pointer has been inside
  the canvas
- **THEN** the canvas shows the brush outline at the canvas centre

#### Scenario: Size changes update the ring live

- **WHEN** the picker is open and its Size control is changed
- **THEN** the canvas outline's diameter follows the new size without a pointer
  move over the canvas

#### Scenario: Hardness changes keep the ring live

- **WHEN** the picker is open and its Hardness control is changed
- **THEN** the canvas outline remains visible at the retained position with the
  current size

#### Scenario: Moving onto the picker keeps the ring

- **WHEN** the picker is open, the ring is showing, and the pointer leaves the
  canvas for the picker
- **THEN** the ring stays visible at the retained position

#### Scenario: Closing clears the ring

- **WHEN** the picker closes
- **THEN** the canvas brush outline is cleared

### Requirement: Brush tip previews follow the theme family

Every engine-painted brush tip preview SHALL draw in the active family's icon
ink — light on the dark family and dark grey on the light family — so the tip
stays visible on either surface. This covers the options bar's tip button, the
Brush Preset picker's preview, and its grid thumbnails, shared by the Brush,
Pencil, Clone Stamp, History Brush, Eraser, and every other tool that uses a
brush tip. The picker and the options bar SHALL regenerate those previews when
the palette or style changes, so a live family switch follows. The grid's size
labels SHALL use the theme's content colour.

#### Scenario: Tip previews stay visible in the light family [bpp_light_tip_ink]

- **WHEN** the light family is applied with an options bar tip button and the
  Brush Preset picker present
- **THEN** the tip button, the picker preview, and the grid thumbnails repaint
  in dark ink, and the size labels use the light family's content colour

#### Scenario: Tip previews stay visible in the dark family [bpp_dark_tip_ink]

- **WHEN** the dark family is applied with an options bar tip button and the
  Brush Preset picker present
- **THEN** the tip button, the picker preview, and the grid thumbnails paint in
  light ink

### Requirement: Brush preset picker cog menu and New Brush dialog

The Brush Preset picker SHALL show a cog button in its header that opens a
CS6-style menu containing New Brush Preset…, New Brush Group…, Rename Brush…,
Delete Brush…, the checkable display toggles Brush Name, Brush Stroke, Brush
Tip, Show Additional Preset Info, Show Search Bar, and Show Recent Brushes,
Append Default Brushes…, Import Brushes…, Export Selected Brushes…, Get More
Brushes…, Converted Legacy Tool Presets, and Legacy Brushes. Unsupported
external entries SHALL be disabled. New Brush Preset, Rename Brush, Delete
Brush, Append Default Brushes, and Brushes library import/export SHALL act on
the Brushes preset library, and display toggles SHALL refresh the grid.

The header SHALL also show a `+` button that opens the New Brush dialog with a
preview of the current tip, a Name field defaulting to `Soft Round <size> 1`,
the checkboxes Capture Brush Size in Preset, Include Tool Settings, and Include
Color, and OK/Cancel buttons. Accepting SHALL append a new Brushes preset with
its thumbnail, show it in the picker grid, make it selectable, and let it
paint; cancelling SHALL leave the library unchanged.

#### Scenario: The cog menu and New Brush dialog create a preset

- **WHEN** the `+` button or New Brush Preset… is used to name and accept a new preset
- **THEN** the Brushes library, picker grid, and controller gain that preset, its thumbnail is visible, and painting with it changes the document

#### Scenario: Rename, delete, and search update the grid

- **WHEN** a saved preset is renamed, deleted, or filtered through the shown Search Brushes field
- **THEN** the Brushes library and picker grid reflect the change immediately

#### Scenario: Unsupported library entries are not enabled no-ops

- **WHEN** the cog menu is opened
- **THEN** entries the app does not support (Get More Brushes…, Converted Legacy Tool Presets, Legacy Brushes) are present and disabled

### Requirement: New Brush preset applies saved options

A preset authored with New Brush SHALL preserve the brush tip's orientation
and roundness and apply each transform once. Capture Brush Size in Preset
SHALL control whether selecting a preset restores its saved diameter or
keeps the active diameter. Use Sample Size SHALL restore the sample's longer
dimension in either case. Include Tool Settings SHALL control whether
selecting the preset restores opacity, flow, and blend mode. These choices
SHALL survive saving and loading a native Brushes library. Existing preset
rows without these options SHALL retain their previous selection behavior.

#### Scenario: An angled elliptical brush retains its footprint [bpo_geometry]

- **WHEN** a brush with a quarter-turn angle and 50% roundness is saved and reselected
- **THEN** its stamp retains the original orientation and approximate width and height

#### Scenario: Brush size capture controls preset selection [bpo_size]

- **WHEN** a native library containing presets saved with and without size capture is loaded, and each is selected at a different active size
- **THEN** only the captured preset changes the active diameter, while Use Sample Size restores the original sample dimension for the other preset

#### Scenario: Tool settings opt in survives a native round trip [bpo_settings]

- **WHEN** a native library containing presets saved with and without Include Tool Settings is loaded, and each is selected after changing opacity, flow, and blend mode
- **THEN** only the opted-in preset restores those saved values

#### Scenario: An older sampled preset follows its original diameter [bpo_legacy]

- **WHEN** an existing sampled preset without a size capture choice is selected
- **THEN** the preset's existing diameter behavior is preserved

### Requirement: Compact Mixer Brush picker

The Brush Preset picker SHALL present a compact variant for the Mixer Brush with the preview, Size and Hardness rows and sliders, shared tip geometry fields, and Size Control, hiding the preset grid and preset name. The compact variant SHALL use the shared PaintOptions and dismiss like the common picker.

#### Scenario: Compact Mixer picker layout [bpp_mixer_compact]
- **WHEN** the Brush Preset picker is opened with the Mixer Brush active
- **THEN** the preview, Size, Hardness, Spacing, Angle, Roundness, and Size Control are visible, the preset grid is hidden, and the preview shows the current tip

#### Scenario: Compact Mixer picker follows shared tip edits [bpp_mixer_live]
- **WHEN** the shared brush options change outside the compact picker or a compact field changes
- **THEN** the compact controls and the canvas brush preview mirror the current brush tip

#### Scenario: Compact Mixer picker pressure warning [bpp_mixer_warning]
- **WHEN** a pressure-based Size Control is chosen without tablet pressure
- **THEN** the warning icon appears beside the Size Control and disappears when pressure is available or Off is chosen

### Requirement: Imported bristle presets apply

Choosing an imported bristle preset SHALL turn the bristle toggle on, set its
Shape, Bristles, Length, Thickness, and Stiffness, set the size, angle, and
spacing, and leave no sampled tip selected. The preset SHALL have a thumbnail.

#### Scenario: An imported bristle brush is chosen [bpp_imported_bristle]

- **WHEN** an `.abr` file with one bristle brush is imported and that brush is chosen
- **THEN** the controller reports a bristle tip with the file's shape, settings, size, and spacing

### Requirement: Brush sections and search

The Brush Preset picker SHALL list brushes under section headers. Built-in
brushes SHALL be grouped as General, Dry Media, Wet Media, and Special Effects
Brushes. Brushes imported from a `.abr` file SHALL be grouped under its file name,
and that name SHALL survive saving the library. Other brushes SHALL be under My
Brushes. A group the user chose SHALL take the place of these sections. Clicking a header SHALL collapse or expand its section.

The Search Brushes field SHALL be visible by default whenever the grid is. It
SHALL keep the brushes whose own name or section name contains the text, ignoring
case, including those in collapsed sections. Show Search Bar SHALL hide it.

#### Scenario: Built-in brushes are listed in families [bpp_sections]

- **WHEN** the picker opens with the default library
- **THEN** every brush is under one of the four families and each header takes a full row

#### Scenario: An imported file is a section [bpp_section_import]

- **WHEN** a `.abr` file is imported and the library is saved and read back
- **THEN** its brushes are listed under the file name both times

#### Scenario: A header collapses its section [bpp_section_collapse]

- **WHEN** a header is clicked, a brush in it is searched for, and the header is clicked again
- **THEN** the brushes hide, the search still finds the brush, and all of them return without changing the current brush

#### Scenario: Search is ready when the picker opens [bpp_search_default]

- **WHEN** the picker opens and part of a brush or section name is typed
- **THEN** the search field is already visible and only matching brushes and their headers remain

### Requirement: Brush groups

The user SHALL be able to edit the picker's sections as groups. New Brush Group…
SHALL ask for a name and move the selected brushes into the new group. Ctrl or
Shift with a click SHALL extend the selection without changing the current brush.
A header's context menu SHALL offer Rename Group…, Move Group Up, and Move Group
Down. A brush's context menu SHALL offer Move to Group with every group and
default section. Dragging the selected brushes onto a section SHALL move them
there, and dragging a header onto a section SHALL give the group that place.

Moved brushes SHALL be listed last in their group. A name another group has,
ignoring case, SHALL be refused. A group without brushes SHALL NOT be listed.
Groups, their order, and their brushes SHALL survive saving the library, and a
group edit SHALL keep the current brush. The picker SHALL stay open while its
menus and dialogs are used.

#### Scenario: A group is created from the selection [bpg_create]

- **WHEN** two brushes are selected and New Brush Group… is given a name
- **THEN** a last section with that name holds both, also after a save, and the current brush is the same

#### Scenario: A group is renamed [bpg_rename]

- **WHEN** a collapsed group is renamed
- **THEN** it keeps its place, its brushes, and its collapsed state under the new name

#### Scenario: A taken name is refused [bpg_taken]

- **WHEN** a group is given another group's name in different case
- **THEN** a warning is shown and the groups do not change

#### Scenario: A brush moves to another group [bpg_move_brush]

- **WHEN** a brush is moved to another group and back
- **THEN** it is last in each group in turn, and the group order does not change

#### Scenario: A group moves [bpg_move_group]

- **WHEN** the first group is moved down
- **THEN** it is second, also after a save, and it cannot have been moved up before

#### Scenario: Dragging moves brushes and groups [bpg_drag]

- **WHEN** two brushes are dropped on a section and a header is dropped on another section
- **THEN** the brushes are in that section and the group is at the other's place

#### Scenario: Appended defaults keep the order [bpg_append]

- **WHEN** a group is moved and the default brushes are appended
- **THEN** the group order does not change

### Requirement: New Brush keeps a bristle tip

New Brush Preset SHALL save a bristle tip as a bristle preset with its Shape,
Bristles, Length, Thickness, Stiffness, angle, and spacing. Capture Brush Size in
Preset, Include Tool Settings, and Include Color SHALL apply to it as to other
presets. The Dual Brush tip list SHALL NOT offer it. Tip previews SHALL show the
whole of a bristle tip's tracks.

#### Scenario: A bristle tip is saved as a preset [bpb_author]

- **WHEN** bristle presets with and without size and tool settings are created, saved, read back, and chosen
- **THEN** both restore the bristle settings, only the first restores size and opacity, and neither is a Dual Brush tip

#### Scenario: Long bristles fit the preview [bpb_preview]

- **WHEN** a 200 px bristle tip at 500 % Length is drawn as an icon in each shape
- **THEN** no track touches the icon's edge

### Requirement: Group order and reserved names

Moving a brush SHALL NOT change the order of the remaining groups, also when the
library interleaves them or the brush was the first of its group. A stored group
with the name of the recent section SHALL be listed as an ordinary group under a
different name.

#### Scenario: A group's first brush moves away [bpg_order]

- **WHEN** the first brush of a group, or every built-in brush of a family that holds other brushes, is moved to another group
- **THEN** the groups keep their order

#### Scenario: A file is named like the recent section [bpg_reserved]

- **WHEN** `Recent Brushes.abr` is imported and its group is renamed
- **THEN** the group is listed as `Recent Brushes 2` and then under its new name
