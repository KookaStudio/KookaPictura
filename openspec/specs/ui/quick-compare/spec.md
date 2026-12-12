# ui/quick-compare Specification

## Purpose
Quick Compare (#1515, CC 28.0): a view-only comparison of a canvas against the document as its window received it. Covers its entry points, baseline, split and Single views, compare bars, navigation and exit rules.

## Requirements

### Requirement: Quick Compare entry points
The system SHALL register a checkable command `view.quickCompare`, labelled
"Quick Compare", under the View menu, with no default shortcut. The keyboard
shortcuts editor SHALL list it so that a shortcut can be assigned. The toolbox
footer SHALL show a checkable Quick Compare button directly below the Quick
Mask button and above the Screen Mode button in a one-column toolbox. In a
two-column toolbox, the button SHALL sit on its own row below the Quick Mask and
Screen Mode pair, so the footer is never wider than the tool grid. The button
and the command SHALL both toggle the active canvas window's comparison, and
SHALL show checked exactly while that window is comparing. Both SHALL be
disabled when no document is open.

#### Scenario: Toolbox button toggles the comparison [qc_entry_toolbox]
- **WHEN** the user clicks the Quick Compare toolbox button with a document open,
  then clicks it again
- **THEN** the active canvas enters the comparison and the button shows checked,
  and the second click ends the comparison and clears the check

#### Scenario: View menu command shares the state [qc_entry_menu]
- **WHEN** the user triggers View > Quick Compare
- **THEN** the active canvas enters the comparison, and both the menu item and
  the toolbox button show checked

#### Scenario: No default shortcut, but one can be assigned [qc_shortcut]
- **WHEN** the command table and the keyboard shortcuts editor are inspected
- **THEN** `view.quickCompare` has no default shortcut and is listed as an
  assignable View command

#### Scenario: Disabled without a document [qc_no_document]
- **WHEN** no document is open
- **THEN** the command and the toolbox button are disabled

#### Scenario: Footer layout in both column modes [qc_footer_layout]
- **WHEN** the toolbox switches between one and two columns
- **THEN** the Quick Compare button keeps a tool slot's size, sits between Quick
  Mask and Screen Mode vertically in one column, sits below that pair in two
  columns, and the toolbox content width still equals the grid width

### Requirement: Quick Compare baseline
The before image SHALL be the document as it was when it was installed in its
canvas window: opened from a file, created, duplicated, or made by New Document
from a history state or snapshot. Edits, undo, redo, history jumps, Clear History
and Save SHALL NOT change the baseline. Opening the file again SHALL give the new
window a baseline taken from the reopened file. The system SHALL keep the
baseline without copying pixel data that the current document still shares.

#### Scenario: Before shows the opened state after edits [qc_baseline_open]
- **WHEN** a document is opened, a layer is painted, and Quick Compare is entered
- **THEN** the before side shows the pixels as opened, and the after side shows
  the painted pixels

#### Scenario: New documents compare against their initial fill [qc_baseline_new]
- **WHEN** a new white document is created, filled red, and compared
- **THEN** the before side is white and the after side is red

#### Scenario: Save does not move the baseline [qc_baseline_save]
- **WHEN** the user edits, saves, edits again, and compares
- **THEN** the before side still shows the state as opened, not as saved

#### Scenario: Reopening takes a new baseline [qc_baseline_reopen]
- **WHEN** an edited document is saved, closed, and reopened, then compared
- **THEN** the before side shows the saved pixels

#### Scenario: History operations leave the baseline [qc_baseline_history]
- **WHEN** the user edits, undoes, redoes, and runs Clear History, then compares
- **THEN** the before side still shows the state as opened

#### Scenario: Baseline shares unedited pixels [qc_baseline_shared]
- **WHEN** a document is installed in a view
- **THEN** its baseline shares the document's layer pixel storage until a layer
  is edited, and an edit to the document does not change the baseline's pixels

### Requirement: Quick Compare view modes
The comparison SHALL offer three view modes: Left/Right Split View, Top/Bottom
Split View, and Single View. Left/Right Split View SHALL be the default for a
canvas window's first comparison, and a window SHALL reopen in its last mode. A
split SHALL show the before image on the left (or top) side of a divider and the
live canvas on the right (or bottom) side. The divider SHALL be a one-pixel
white line across the visible document with a round handle at its middle.
Dragging the line or the handle SHALL move it, kept within the document's
visible bounds so the split never leaves the image. The divider position SHALL
be a fraction of the canvas widget, starting at one half, so it stays put on
screen while the image is zoomed or panned as long as the document covers that
position; a divider at a document edge SHALL follow that edge. The drawn line,
the Before clip and the grab zone SHALL all derive from the same clamped
position. Single View SHALL first show the before image. A left click on the
canvas that does not drag, or the Show After / Show Before row of the compare
bar's "…" menu, SHALL flip Single View between before and after. A small
"Before" or "After" label SHALL name the side shown in Single View, and each
side of a split SHALL be labelled the same way. Choosing a mode in either
compare bar SHALL update the other bar.

#### Scenario: Left/right split [qc_split_lr]
- **WHEN** the comparison starts on a document whose before and after differ
- **THEN** pixels left of the divider show the before image, pixels right of it
  show the live canvas, and the divider starts at half the canvas width

#### Scenario: Top/bottom split [qc_split_tb]
- **WHEN** the user chooses Top/Bottom Split View
- **THEN** pixels above the divider show the before image and pixels below it
  show the live canvas

#### Scenario: Dragging the divider [qc_divider_drag]
- **WHEN** the user drags the divider to a quarter of the canvas width
- **THEN** the before side ends at the new position, the document is unchanged,
  and no tool receives the drag

#### Scenario: Divider stays inside the document [qc_divider_bounds]
- **WHEN** the document is zoomed out with empty canvas around it, and the user
  drags the divider past the document's left, right, top, or bottom edge
- **THEN** the divider pins to that edge, the split stays within the image, and
  the whole document shows the side the divider leaves visible

#### Scenario: Line and grab zone stop at the document [qc_divider_chrome]
- **WHEN** the document is smaller than the canvas and the divider is inside it
- **THEN** the drawn line and handle stop at the document edges, and a press in
  the empty margin at the divider column pans instead of grabbing the divider

#### Scenario: Rotated view clamps to the rotated document [qc_divider_rotated]
- **WHEN** Rotate View is turned and the divider is dragged past the document's
  visible edge
- **THEN** the divider pins to the rotated document's edge rather than the
  canvas widget's edge

#### Scenario: Divider stays on screen while panning [qc_divider_pan]
- **WHEN** the user pans or zooms the canvas during a split comparison
- **THEN** the divider keeps its position in the canvas widget

#### Scenario: Single View flips on click [qc_single_toggle]
- **WHEN** the user chooses Single View, then clicks the canvas without dragging,
  then uses the "…" menu row
- **THEN** the canvas first shows the before image labelled "Before", the click
  shows the live canvas labelled "After", and the menu row flips back to Before

#### Scenario: Both bars stay in sync [qc_mode_sync]
- **WHEN** the user changes the mode in the floating compare bar
- **THEN** the options-bar mode menu shows the same mode, and the reverse holds

#### Scenario: A window remembers its mode [qc_mode_remembered]
- **WHEN** a comparison ends in Top/Bottom Split View and is entered again in the
  same window
- **THEN** it opens in Top/Bottom Split View

### Requirement: Quick Compare canvas size changes
When the document's size differs from the baseline's, the before image SHALL be
drawn at its own pixel size, anchored at the canvas origin, and clipped to the
current canvas. Before-side canvas areas that the before image does not cover
SHALL show the transparency checkerboard and SHALL NOT show the live canvas.

#### Scenario: Before after a crop or canvas growth [qc_size_changed]
- **WHEN** a 32×32 document is enlarged to 48×48 with Canvas Size anchored at the
  top left and compared in Single View showing before
- **THEN** the top-left 32×32 shows the opened pixels and the rest of the canvas
  shows the transparency checkerboard

### Requirement: Quick Compare is view-only
While a canvas window is comparing, canvas mouse and tablet input SHALL NOT
reach the active tool. A left drag on the canvas that does not grab the divider
SHALL pan when the compare page's Hand button is selected (the default). When
the Zoom button is selected, a click SHALL zoom in about the pointer, and an
Alt-click SHALL zoom out. Space-drag panning, the wheel, the View zoom commands
and Rotate View SHALL keep working. Entering, using and ending the comparison
SHALL NOT change the document's pixels, layers, selection, history states or
modified flag.

#### Scenario: Tools receive no canvas input [qc_no_edit]
- **WHEN** the Brush tool is active, the comparison is entered, and the user drags
  across the after side of the canvas
- **THEN** the drag pans the view, no stroke is painted, and the history has no
  new state

#### Scenario: Zoom and Hand while comparing [qc_zoom_pan]
- **WHEN** the user selects the compare page's Zoom button and clicks the canvas,
  Alt-clicks, then selects Hand and drags
- **THEN** the click zooms in about the pointer, the Alt-click zooms out, and the
  drag pans

#### Scenario: Comparison preserves the document's edits [qc_preserves_edits]
- **WHEN** a document with several edits is compared in every mode, the divider
  is dragged, Single View is flipped, and the comparison ends
- **THEN** the composite pixels, layer count, selection, history count and current
  state, and modified flag equal those before the comparison

### Requirement: Quick Compare bars
While the active canvas window is comparing, the options bar SHALL show a compare
page in place of the tool's options. The page SHALL hold the Quick Compare icon,
a mode menu, Zoom and Hand buttons (exactly one of them checked), and a ✓ button
that ends the comparison. The comparing canvas SHALL show a floating compare bar,
centred near its bottom edge. The bar SHALL hold a grip, the label "Compare",
the mode menu, a "…" menu, and a Done button. The "…" menu's Show After / Show
Before row SHALL be enabled only in Single View. Dragging the grip SHALL move the
bar within the canvas. When the comparison ends, the options bar SHALL return to
the active tool's options and the floating bar SHALL be hidden.

#### Scenario: Options bar compare page [qc_options_page]
- **WHEN** the comparison starts and later ends
- **THEN** the options bar shows the compare page with the mode menu, the Zoom and
  Hand buttons and ✓ while comparing, and the active tool's page afterwards

#### Scenario: Floating compare bar [qc_floating_bar]
- **WHEN** the comparison starts, and the user drags the bar's grip
- **THEN** the bar is shown centred near the canvas bottom with the Compare
  label, the mode menu, "…" and Done, and the grip drag moves it but keeps it
  inside the canvas

#### Scenario: Show After / Show Before availability [qc_more_menu]
- **WHEN** the "…" menu is opened in a split mode and then in Single View
- **THEN** its Show After / Show Before row is disabled in the split mode and
  enabled in Single View

### Requirement: Ending Quick Compare
The comparison SHALL end when the user toggles the toolbox button or View >
Quick Compare again, clicks Done or ✓, presses Enter or Escape with the canvas
focused, or picks any tool. Closing the document SHALL end its windows'
comparisons. Ending SHALL restore the canvas's normal rendering and tool input.

#### Scenario: Done, ✓ and keys end it [qc_exit_controls]
- **WHEN** the comparison is ended by Done, then (after re-entering) by ✓, by
  Enter, and by Escape
- **THEN** each ends the comparison, the button and command clear their check,
  and the canvas shows only the live document

#### Scenario: Picking a tool ends it [qc_exit_tool]
- **WHEN** the user picks the Eraser tool from the toolbox while comparing
- **THEN** the comparison ends and the Eraser's options are shown

#### Scenario: Tool input resumes after exit [qc_tool_resumes]
- **WHEN** the comparison ends and the user drags with the Brush tool
- **THEN** a stroke is painted and recorded as one history state

### Requirement: Quick Compare per window
Comparison state SHALL belong to a canvas window. Entering it in one window SHALL
NOT affect other windows, including another window on the same document. The
command's checked state, the toolbox button, the options-bar page and the
floating bar SHALL follow the active window.

#### Scenario: Windows compare independently [qc_per_window]
- **WHEN** document A is compared and the user activates document B
- **THEN** B's canvas shows no comparison, the button and command show
  unchecked, and the options bar shows the tool's page; returning to A shows A
  still comparing with a checked button and the compare page
