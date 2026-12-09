# Spec Delta

## MODIFIED Requirements

### Requirement: Floating document window

A floating document window SHALL show a header carrying the active document
window's full label, elided only to the header's width, followed by the modified
marker while that document is modified, and the window controls. The window
SHALL host one or more document windows as tabs. A document opened while the
float is active SHALL open as a tab in that float, not in the tab strip behind
it. Selecting a tab SHALL make its document the active document. The header
close control SHALL close the active tab, and the window SHALL close with its
last tab. The window SHALL stay above the application frame and hide with it. A
floating window's header SHALL stay inside the document area when the window is
placed by a command, so that no command produces an unreachable window.

On every platform, a floating document window SHALL be a frameless top-level
window with the application icon, so the desktop shows it as its own object with
its own taskbar entry, and it SHALL be transient for the application frame.
Where the compositor owns top-level placement (Wayland), the compositor SHALL
place the window and move it when its header is dragged.

#### Scenario: Header label follows the active tab [dtw_float_header_label]
- **WHEN** the active document in a floating window is modified
- **THEN** its header shows the label followed by the modified marker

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

#### Scenario: Closing the last window of a floating document [dtw_float_close]
- **WHEN** an unmodified document's only window floats and the user uses its
  header close control
- **THEN** the floating window and the document close, and the empty workspace
  shows when no other document is open

## ADDED Requirements

### Requirement: Floating window minimize and maximize controls

A floating document window's header SHALL show a minimize control and a maximize
control before the close control. The minimize control SHALL minimize the window
to the taskbar, from which activating its document restores it. The maximize
control SHALL fill the screen's available area, above the application, and SHALL
restore the geometry the window had before the maximize when activated again.
Maximizing SHALL NOT change the window's zoom, scroll position, or the
document's history or modified state. A maximized window SHALL NOT move by a
header drag.

#### Scenario: Minimize sends the float to the taskbar [dtw_float_minimize_taskbar]

- **WHEN** the user clicks a floating window's minimize control
- **THEN** the window is minimized to the taskbar, and activating its document from the Window menu restores it

#### Scenario: Maximize fills the screen and restores [dtw_float_maximize_screen]

- **WHEN** a floating window is maximized and then restored
- **THEN** while maximized it fills the screen's available area and restoring returns it to its previous geometry

### Requirement: Floating window status bar

A floating document window SHALL show a status bar along its bottom edge, below
the tabs. The status bar SHALL contain an editable magnification field that
shows the active tab's zoom as an integer percent and a document-sizes readout
in the form `Doc: <used>/<limit>`. Committing a percentage SHALL set the active
window's zoom about the canvas centre and SHALL NOT change another window of the
same document. The field and the readout SHALL follow the active window's zoom
and its document's size as they change. Tabbed windows and tile panes SHALL NOT
show a per-window status bar and SHALL keep the application status bar.

#### Scenario: The field reads and drives the window's zoom [dtw_float_status_zoom]

- **WHEN** two windows of one document are at different zooms and the user commits a new percentage in one floating window's status bar, and then the same window's zoom is changed from another control
- **THEN** the committed percentage changes that window's zoom and leaves the other window's zoom unchanged, and the field follows the later zoom change

#### Scenario: The readout shows the document sizes [dtw_float_status_doc_sizes]

- **WHEN** a document is shown in a floating window
- **THEN** its status bar shows `Doc: <used>/<limit>` for that document
