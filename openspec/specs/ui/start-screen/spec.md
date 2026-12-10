# ui/start-screen Specification

## Purpose
Covers the empty document area with a branded start screen that offers New,
Open, and the ten most recent files, drawn in the bundled Cantarell Light and
Cinzel Black faces. A non-parity feature added by owner decision (#1804).

## Requirements

### Requirement: Start screen over the empty document area

The system SHALL cover the document area with a start screen card whenever no
document is open, including at launch and after the last document closes, and
SHALL hide it while any document, including a loading one, is open. The card
SHALL stay above the document area's pages. It SHALL keep the mockup's
1112 × 665 proportions, centred in the area with a 5 percent margin, and be at
most 1280 pixels wide. This is a non-parity feature;
CS6 has no start screen.

#### Scenario: Shown on an empty workspace [start_shown]

- **WHEN** the main window opens with no document
- **THEN** the start screen is visible, covers the document area, and is the
  topmost widget at the card's centre

#### Scenario: Hidden while a document is open [start_hidden]

- **WHEN** a document is created and then closed
- **THEN** the start screen is hidden while the document is open and visible
  and topmost again after it closes

#### Scenario: The card scales with the area [start_layout]

- **WHEN** the document area is 800 × 500, 2400 × 1600, or 1200 × 400 pixels
- **THEN** the card keeps the 1112:665 aspect, is centred inside the area, and
  is at most 1280 pixels wide

### Requirement: Start screen actions

The start screen SHALL offer a "New..." button that runs File > New and an
"Open..." button that runs File > Open, both through the command registry. A
left double-click on the start screen outside its controls SHALL run File >
Open, as the empty workspace does.

#### Scenario: The buttons run New and Open [start_buttons]

- **WHEN** the user clicks "New...", then "Open..."
- **THEN** the New document dialog opens, then the Open file dialog opens

#### Scenario: Double-click opens [start_double_click]

- **WHEN** the user double-clicks the margin outside the card
- **THEN** the Open file dialog opens

### Requirement: Recent files on the start screen

The start screen SHALL list, under a "Recent Files" heading, the first ten
entries of the recent-file list that still exist on disk, newest first, each
showing the file name with the full path as its tooltip. The list SHALL follow
changes to the recent-file list. Clicking an entry SHALL open that file through
the File > Open Recent route.

#### Scenario: At most ten existing files [start_recent]

- **WHEN** the recent-file list holds a missing path followed by twelve existing
  files
- **THEN** the start screen lists the first ten existing files in order, with
  their names as text and their paths as tooltips, and shorter lists hide the
  unused rows

#### Scenario: A recent entry opens its file [start_recent_open]

- **WHEN** the user clicks a recent entry
- **THEN** that file opens, the start screen hides, and after the document
  closes the file is first in the list

### Requirement: Bundled start screen faces

The system SHALL ship Cantarell Light and Cinzel Black under `assets/fonts/`,
registered in `assets/pictura.qrc`, with their SIL Open Font License 1.1 texts
at `LICENSES/Cantarell-OFL.txt` and `LICENSES/Cinzel-OFL.txt` and their sources
recorded in `assets/PROVENANCE.md`. The start screen SHALL draw "Kooka Studio"
in Cantarell Light and "Pictura" in Cinzel Black.

#### Scenario: The faces resolve [start_fonts]

- **WHEN** the start screen's brand fonts are requested
- **THEN** the resources exist and resolve to a Cinzel family at Black weight
  and a Cantarell family at Light weight

#### Scenario: The card matches the mockup [start_visual]

- **WHEN** the application opens with no document
- **THEN** the card, arc, mascot, wordmark, buttons and recent list sit where
  the owner's mockup places them
