# tools/stroke-path Specification

## Purpose
Strokes a path or its selected subpaths with a chosen painting tool's own options, from the Paths panel.

## Requirements

### Requirement: Stroke Path dialog

Stroke Path… and Stroke Subpath… SHALL open a dialog with a Tool list
(Pencil, Brush, Eraser, Background Eraser, Clone Stamp, Pattern Stamp,
History Brush, Art History Brush, Smudge, Blur, Sharpen, Dodge, Burn, Sponge,
Mixer Brush) and a Simulate Pressure checkbox, defaulting to Brush with
Simulate Pressure off. OK SHALL drive the chosen tool along each subpath with
that tool's current options, as one "Stroke Path" history state however many
subpaths the path has. Cancel SHALL change nothing. A tool that refuses to
paint (a Clone Stamp with no source, a locked layer) SHALL leave the document
and history unchanged. An Alt-click on the panel's Stroke button SHALL open the
same dialog, and a plain click SHALL stroke at once with the tool and Simulate
Pressure last accepted.

#### Scenario: OK strokes with the chosen tool [stroke_dialog_ok]

- **WHEN** a Work Path with two square subpaths is targeted on a white layer, Stroke Path… is chosen with Pencil and OK is pressed
- **THEN** both squares' outlines are painted in the foreground colour, the inside stays white, and the history grew by one state named "Stroke Path"

#### Scenario: Cancel changes nothing [stroke_dialog_cancel]

- **WHEN** the Stroke Path dialog is cancelled
- **THEN** the history count and the layer's pixels are unchanged

#### Scenario: Alt-click opens the dialog and a plain click repeats it [stroke_alt_click]

- **WHEN** the Stroke button is Alt-clicked, Eraser is chosen and OK is pressed on a red layer, then Undo, then the Stroke button is clicked plainly
- **THEN** the Alt-click opens the dialog, and the plain click erases along the path without a dialog

#### Scenario: Every listed tool strokes [stroke_every_tool]

- **WHEN** each listed tool strokes a square path on a textured layer with a Clone Stamp source set
- **THEN** each tool changes pixels along the path and adds exactly one "Stroke Path" state

### Requirement: Stroke path samples

A stroke SHALL follow the path flattened and resampled at most 2 px apart. Each
open subpath SHALL be one run from its first to its last point, and each closed
subpath one run that returns to its first point. Without Simulate Pressure
every sample's pressure SHALL be 1. With it, the pressure SHALL be
`sin(π·s/L)` of the arc length `s` along a run of length `L`: 0 at both ends
and 1 midway. This approximates CS6's undocumented taper.

#### Scenario: Resampled runs [stroke_runs]

- **WHEN** a closed 100 px square path is turned into runs
- **THEN** there is one run, consecutive samples are at most 2 px apart, and the run ends at its first point

#### Scenario: Simulated pressure tapers [stroke_pressure]

- **WHEN** an open 100 px line is turned into runs with Simulate Pressure on and off
- **THEN** with it on, the first and last pressures are 0 and the midpoint's is 1; with it off, every pressure is 1

### Requirement: Stroke Subpath

Stroke Subpath SHALL stroke only the subpaths selected with the Path Selection
or Direct Selection tool, as one "Stroke Subpath" history state. While subpaths
are selected, the panel's Stroke button SHALL act on them.

#### Scenario: Only listed subpaths become runs [stroke_subpath_runs]

- **WHEN** a path holds three subpaths and only the third is listed
- **THEN** there is one run, lying on the third subpath

#### Scenario: Stroke Subpath from the menu [stroke_subpath_menu]

- **WHEN** the Path Selection tool selects the second of two squares and Stroke Subpath… is accepted with Pencil
- **THEN** only the second square's outline is painted, and the newest history state is "Stroke Subpath"
