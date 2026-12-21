## MODIFIED Requirements

### Requirement: Floating document window

A floating document window SHALL show a header carrying the Pictura application
icon on the left, the active document window's full label beside it, elided
only to the header's width, followed by the modified marker while that document
is modified, and the window controls on the right. The window SHALL host one or
more document windows as tabs. A document opened while the float is active
SHALL open as a tab in that float, not in the tab strip behind it. Selecting a
tab SHALL make its document the active document. The header close control SHALL
close the active tab, and the window SHALL close with its last tab. The window
SHALL stay above the application frame and hide with it. A floating window's
header SHALL stay inside the document area when the window is placed by a
command, so that no command produces an unreachable window.

On every platform, a floating document window SHALL be a frameless top-level
window with the application icon, so the desktop shows it as its own object with
its own taskbar entry, and it SHALL be transient for the application frame.
Where the compositor owns top-level placement (Wayland), the compositor SHALL
place the window and move it when its header is dragged. On macOS the window
SHALL sit at the normal window level as a child window of the application
frame's window, so that a dialog opens above it, and SHALL NOT hide when the
application deactivates, so that reactivating Pictura shows the frame and its
floating windows together.

#### Scenario: Header label follows the active tab [dtw_float_header_label]
- **WHEN** the active document in a floating window is modified
- **THEN** its header shows the label followed by the modified marker

#### Scenario: Header carries the application icon [dtw_float_standalone_header]
- **WHEN** a document tab is dragged out of a multi-document tab bar
- **THEN** exactly one standalone floating window appears with no visible tab strip, the Pictura icon and document title on the left of its header, and the minimize, maximize-restore, and close controls on the right

#### Scenario: Hosting follows the platform [dtw_float_hosting]
- **WHEN** a document is floated with in-frame hosting forced for testing, and
  again with the platform's own hosting
- **THEN** the window is a child overlay of the frame in the first case and a
  top-level window with the application icon parented to the frame in the
  second, whatever the platform

#### Scenario: A float on Wayland is a top-level window [dtw_float_toplevel_wayland]
- **WHEN** the platform reports Wayland and a document is floated
- **THEN** the window is a top-level window transient for the frame, and a
  header drag that drops on the tab strip docks it

#### Scenario: A document opens as a tab in the active float [dtw_float_tabs]
- **WHEN** a floating window is active and the user opens another image
- **THEN** the new document becomes a tab in that floating window, the tab strip
  behind it is unchanged, and selecting the tab makes the new document active

#### Scenario: A float on macOS is a normal-level child of the frame [dtw_float_macos_level]
- **WHEN** a document is floated on macOS with the platform's own hosting and
  the window is shown
- **THEN** the window is a normal (not tool) window that does not hide when
  the application deactivates, its native window level is the normal level, and
  its native parent window is the frame's native window

#### Scenario: A dialog opens above a macOS float [dtw_float_macos_dialog]
- **WHEN** a document floats on macOS and the user opens Layer ▸ Layer Style
- **THEN** the Layer Style dialog shows above the floating window

#### Scenario: Reactivation restores the frame with its floats [dtw_float_macos_reactivate]
- **WHEN** a document floats on macOS, the user switches to another
  application, then switches back to Pictura
- **THEN** the application frame and the floating window are both shown, the
  floating window above the frame

#### Scenario: Closing the last window of a floating document [dtw_float_close]
- **WHEN** an unmodified document's only window floats and the user uses its
  header close control
- **THEN** the floating window and the document close, and the empty workspace
  shows when no other document is open

### Requirement: Floating window status bar

A floating document window SHALL show a status bar along its bottom edge, below
the tabs. The status bar SHALL contain an editable magnification field that
shows the active tab's zoom as an integer percent, a separator, a readout
showing the selected document readout, and a small menu control that switches
the readout. The readout SHALL default to Document Dimensions in the form
`<width> px x <height> px (<ppi> ppi)`. The menu SHALL list, in order, Document
Sizes, Document Profile, Document Dimensions, Measurement Scale (when the
Extended edition is active), Scratch Sizes, Efficiency, Timing, Current Tool,
32-bit Exposure, Save Progress, Smart Objects, and Layer Count; the active
readout SHALL be checked. Selecting a readout SHALL show it in the footer and
SHALL stay in sync with document and view changes using the same readout
formatting as the application status bar. Committing a percentage SHALL set the
active window's zoom about the canvas centre and SHALL NOT change another
window of the same document. The field and the readout SHALL follow the active
window's zoom and its document's state as they change. Tabbed windows and tile
panes SHALL NOT show a per-window status bar and SHALL keep the application
status bar.

#### Scenario: The field reads and drives the window's zoom [dtw_float_status_zoom]

- **WHEN** two windows of one document are at different zooms and the user commits a new percentage in one floating window's status bar, and then the same window's zoom is changed from another control
- **THEN** the committed percentage changes that window's zoom and leaves the other window's zoom unchanged, and the field follows the later zoom change

#### Scenario: The readout shows the document sizes [dtw_float_status_doc_sizes]

- **WHEN** a document is shown in a floating window and Document Sizes is chosen
- **THEN** its status bar shows `Doc: <used>/<limit>` for that document

#### Scenario: The footer defaults to document dimensions [dtw_float_readout_default]

- **WHEN** a document is shown in a floating window
- **THEN** its status bar shows the zoom, a separator, and `<width> px x <height> px (<ppi> ppi)` for that document

#### Scenario: The readout menu lists the document readouts [dtw_float_readout_menu]

- **WHEN** the floating window's footer menu is opened
- **THEN** it lists the document readouts in order, with the active readout checked

#### Scenario: Choosing a readout switches the footer [dtw_float_readout_switch]

- **WHEN** the user chooses another entry from the floating window's footer menu
- **THEN** the footer shows that readout and checks only that entry

#### Scenario: Readouts follow document changes [dtw_float_readout_sync]

- **WHEN** the document's dimensions or layers change while a floating window is shown
- **THEN** the floating window's footer shows the updated readout

#### Scenario: Re-docking restores the tabbed layout [dtw_float_redock_standalone]

- **WHEN** a standalone floating window is re-docked into the document tab strip
- **THEN** the floating window is gone and the document is a tab again

### Requirement: Single-document floating window has no tab strip

A floating document window holding one document SHALL show only its header,
status bar and the document, with no tab strip. It SHALL show its tab strip
while it holds two or more documents, and SHALL hide it again when it is back
to one.

#### Scenario: One document, no tabs [dtw_float_single_no_tabs]
- **WHEN** a document is floated alone
- **THEN** the floating window's tab strip is hidden and its header names the
  document

#### Scenario: Tabs return with a second document [dtw_float_multi_tabs]
- **WHEN** a second document opens in the active floating window, and then
  one of the two is closed
- **THEN** the tab strip shows two tabs, and is hidden again after the close
