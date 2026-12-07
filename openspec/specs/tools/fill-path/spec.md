# tools/fill-path Specification

## Purpose
Fills a path or its selected subpaths through Edit > Fill's options plus feather and anti-alias, from the Paths panel.

## Requirements

### Requirement: Fill Path dialog

Fill Path… and Fill Subpath… SHALL open Edit > Fill's dialog with a Rendering
group: Contents (Foreground Color, Background Color, Color…, Pattern, History,
Black, 50% Gray, White, with Custom Pattern for Pattern), Mode, Opacity,
Preserve Transparency, Feather Radius (0-250 px, default 0) and Anti-alias
(default on). OK SHALL fill the targeted path's nonzero coverage on the
active layer, limited by any selection, as one "Fill Path" history state.
Cancel SHALL change nothing. An Alt-click on the panel's Fill button SHALL
open the same dialog, and a plain click SHALL fill at once with the settings
last accepted (the foreground colour, Normal, 100 %, no feather and
anti-aliased before any).

#### Scenario: OK fills with the chosen contents [fill_dialog_ok]

- **WHEN** a square Work Path is targeted, Fill Path… is chosen, Contents is set to White on a black layer, and OK is pressed
- **THEN** pixels inside the square are white, pixels outside stay black, and the newest history state is "Fill Path"

#### Scenario: Cancel changes nothing [fill_dialog_cancel]

- **WHEN** the Fill Path dialog is cancelled
- **THEN** the history count and the layer's pixels are unchanged

#### Scenario: Alt-click opens the dialog and a plain click repeats it [fill_alt_click]

- **WHEN** the Fill button is Alt-clicked, Contents is set to 50% Gray and OK is pressed, then Undo, then the Fill button is clicked plainly
- **THEN** the Alt-click opens the dialog, and the plain click fills the square with 50% gray without a dialog

### Requirement: Path fill rendering options

Anti-alias SHALL keep the path's fractional edge coverage; with Anti-alias
off, coverage below 50 % SHALL not paint and coverage at or above it SHALL
paint fully. A Feather Radius above 0 SHALL soften the coverage with the
Gaussian feather that Make Selection uses.

#### Scenario: Anti-alias off gives a hard edge [fill_antialias]

- **WHEN** a triangle path is filled white on black with Anti-alias on and, separately, off
- **THEN** the anti-aliased fill has intermediate edge values, and the aliased fill has only 0 and 255

#### Scenario: Feather softens the edge [fill_feather]

- **WHEN** a square path from x 20 to 80 is filled with Feather Radius 5
- **THEN** the pixel at the square's edge is between the fully filled centre and the unfilled outside, and the pixel 10 px outside the square is still unfilled

### Requirement: Fill Subpath

Fill Subpath SHALL fill only the subpaths selected with the Path Selection or
Direct Selection tool, as one "Fill Subpath" history state. While subpaths
are selected, the panel's Fill button SHALL act on them.

#### Scenario: Only the selected subpath fills [fill_subpath]

- **WHEN** a Work Path holds two disjoint squares and only the second is listed
- **THEN** the fill covers the second square only

#### Scenario: Fill Subpath from the menu [fill_subpath_menu]

- **WHEN** the Path Selection tool selects the second of two squares and Fill Subpath… is accepted
- **THEN** only the second square is filled, and the newest history state is "Fill Subpath"
