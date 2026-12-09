## MODIFIED Requirements

### Requirement: Floating document window

A floating document window SHALL show a header carrying the document window's
full label, elided only to the header's width, followed by the modified marker
while the document is modified, and a close control. The close control SHALL
follow the tab close rules. The window SHALL stay above the application frame
and hide with it. A floating window's header SHALL stay inside the document
area when the window is placed by a command, so that no command produces an
unreachable window.

On every platform, a floating document window SHALL be a frameless top-level
window that is transient for the application frame. Where the compositor owns
top-level placement (Wayland), the compositor SHALL place the window and move
it when its header is dragged. On macOS the window SHALL sit at the normal
window level as a child window of the application frame's window, so that a
dialog opens above it, and SHALL NOT hide when the application deactivates, so
that reactivating Pictura shows the frame and its floating windows together.

#### Scenario: Header label follows the document [dtw_float_header_label]
- **WHEN** a floating document is modified
- **THEN** its header shows the label followed by the modified marker

#### Scenario: Hosting follows the platform [dtw_float_hosting]
- **WHEN** a document is floated with in-frame hosting forced for testing, and
  again with the platform's own hosting
- **THEN** the window is a child overlay of the frame in the first case and a
  top-level tool window parented to the frame in the second, whatever the
  platform

#### Scenario: A float on Wayland is a top-level window [dtw_float_toplevel_wayland]
- **WHEN** the platform reports Wayland and a document is floated
- **THEN** the window is a top-level tool window transient for the frame, and a
  header drag that drops on the tab strip docks it

#### Scenario: A float on macOS is a normal-level child of the frame [dtw_float_macos_level]
- **WHEN** a document is floated on macOS with the platform's own hosting and
  the window is shown
- **THEN** the window asks to stay shown when the application deactivates, its
  native window level is the normal level, and its native parent window is the
  frame's native window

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
