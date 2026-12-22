# application-shell Specification

## Purpose
The Qt6 plus Rust application shell: the cxx-qt bridge, the CMake build, the headless window, the theme, and the status readouts.

## Requirements

### Requirement: CXX-Qt bridge exposes a Rust QObject to C++
The system SHALL define a Rust `QObject` through a `#[cxx_qt::bridge]` module and
SHALL expose it to the C++ shell using `cxx-qt` 0.10 and `cxx-qt-build`, rather
than hand-written `extern "C"` glue.

#### Scenario: C++ constructs the Rust bridge object
- **WHEN** the C++ shell constructs the Rust-defined `PictureView` object
- **THEN** the generated `QObject` is available to C++ and its methods are callable

#### Scenario: Rust owns the bridge state
- **WHEN** the bridged object is destroyed by C++
- **THEN** its Rust-side state is released without a double free

### Requirement: CMake builds the bridge and the C++ shell
The system SHALL build the application from a top-level `CMakeLists.txt` using
C++17, `find_package(Qt6 REQUIRED COMPONENTS Core Gui Widgets)`, and
`cxx_qt_import_crate` (Corrosion) to import the `pictura_app` static library and
link it into the `pictura` executable.

#### Scenario: Configure and build with CMake
- **WHEN** a developer runs `cmake -S . -B build && cmake --build build` with Qt 6 present
- **THEN** CMake imports `pictura_app` and links the `pictura` executable

### Requirement: Qt 6 is discovered through qmake6
The system SHALL locate a Qt 6 `qmake` by preferring `qmake6` over `qmake`,
verifying that `qmake -query QT_VERSION` reports a major version of 6, and SHALL
fail configuration with an error that names the missing package when no Qt 6
`qmake` is found.

#### Scenario: Qt 6 qmake is found
- **WHEN** `qmake6` reports a version starting with `6`
- **THEN** CMake uses it as the Qt discovery executable

#### Scenario: No Qt 6 qmake is available
- **WHEN** neither `qmake6` nor a Qt 6 `qmake` exists on `PATH`
- **THEN** CMake configuration fails with an error naming the Qt 6 development package

### Requirement: The shell reports its application version on the command line

Running `pictura --version` SHALL write one newline-terminated line of the
form `Kooka Pictura <version>` to stdout and exit with status 0. The version
SHALL match the version shown in About. The command MUST work without a display
and MUST NOT start the GUI, probe the GPU, check for updates, or modify session
state.

On Windows the packaged executable SHALL provide this output when stdout is
piped or redirected and SHALL retain its GUI subsystem for normal launches.

#### Scenario: A script reads the version without a display [shell_version_flag]

- **WHEN** a script runs `pictura --version` in an environment without a usable
  Qt platform plugin, using piped or redirected stdout on Windows
- **THEN** the process exits with status 0 and stdout contains exactly one
  line, `Kooka Pictura <version>`, with the build's application version
- **AND** stderr is empty, the session state is untouched, and no update
  request is made

### Requirement: Headless window shell
The system SHALL open a top-level Qt Widgets `QMainWindow` frame containing a
menu bar, a tabbed document area that hosts one canvas per open document, a
status bar, and dock areas, and SHALL run under a headless display server (Xvfb,
the offscreen QPA plugin, or the explicit `--headless` flag) without requiring a
GPU. A normal launch with no document argument SHALL open no document and leave
the document-requiring commands disabled; the scratch document used by the
self-test checks SHALL be created only for a `--self-test` or `--headless` run
that needs it. An explicitly opened or created document SHALL behave as before.

#### Scenario: Run under Xvfb
- **WHEN** the executable is started under `xvfb-run` or with `QT_QPA_PLATFORM=offscreen`
- **THEN** it opens its window and exits without error

#### Scenario: Run with the headless flag
- **WHEN** the executable is started with `--headless`
- **THEN** it opens its window on the offscreen platform and exits without error

#### Scenario: Frame chrome is present at startup
- **WHEN** the window is shown
- **THEN** the menu bar, tabbed document area, status bar, and dock area exist

#### Scenario: No document open
- **WHEN** the frame starts with no document loaded
- **THEN** document-requiring commands are disabled and the application does not crash

#### Scenario: A normal launch opens no document [las_no_scratch]
- **WHEN** the application is launched with no document argument and without
  `--self-test` or `--headless`
- **THEN** no tab and no document are created, and the document-requiring
  commands are disabled

#### Scenario: The self-test keeps its scratch document [las_selftest_scratch]
- **WHEN** the application is launched with `--self-test` or `--headless` and no
  document argument
- **THEN** the scratch document the bridge checks depend on is created and the
  self-test runs normally

### Requirement: Bridge self-test mode

The system SHALL provide a `--self-test` mode that exercises the Rust↔Qt bridge,
writes a summary to stderr, and exits non-zero when the bridged image is missing.
The self-test SHALL expose each later milestone as an independently addressable
check with a stable exit code, so a failure names the check. The headless
self-test SHALL assert that the application platform is `offscreen` and SHALL
reserve exit code **152** for a platform mismatch; later checks SHALL allocate
codes from **153** upward. The M44 checks SHALL occupy codes **153–166** and the
M45 checks SHALL occupy codes **167–179**. New checks SHALL take the next free
codes from **299** upward and SHALL live in a `selftest_*.cpp` translation unit
rather than growing `selftest.cpp`.

#### Scenario: Self-test succeeds

- **WHEN** the executable is started with `--self-test` and the bridge returns an image
- **THEN** it prints a self-test summary and exits 0

#### Scenario: Self-test fails on a null image

- **WHEN** the bridge returns no image
- **THEN** the self-test prints a failure and exits with a non-zero status

#### Scenario: The headless platform is asserted

- **WHEN** `--headless --self-test` runs while the application platform is not `offscreen`
- **THEN** the self-test prints a failure and exits **152**

#### Scenario: Milestone checks are independently addressable

- **WHEN** an M45 check fails
- **THEN** the self-test exits with that check's code in the range **167–179** and prints which check failed

#### Scenario: New checks use append-only codes [las_codes]

- **WHEN** a new UI check is added for this change
- **THEN** it takes a code at or above **299**, lives in a new `selftest_*.cpp`
  file, and the existing exit codes are unchanged

### Requirement: Screen modes and canvas colour

The system SHALL support three screen modes -- Standard, Full Screen With Menu
Bar, and Full Screen. The Tools panel's screen-mode button SHALL open a menu
listing the three modes with the active mode checked, and choosing an entry SHALL
switch to that mode; the button's icon SHALL reflect the active mode. `F` SHALL
cycle the modes forward and `Shift+F` backward. `Space+F` SHALL cycle the canvas
background colour.

#### Scenario: Cycle screen modes

- **WHEN** `F` is pressed from Standard mode
- **THEN** the frame enters Full Screen With Menu Bar, and pressing `F` again enters Full Screen

#### Scenario: Reverse the cycle

- **WHEN** `Shift+F` is pressed
- **THEN** the screen mode steps backward through the cycle

#### Scenario: Cycle canvas colour

- **WHEN** `Space+F` is pressed
- **THEN** the canvas background colour advances to the next value

#### Scenario: The screen-mode button opens the mode menu [las_screen_mode_menu]

- **WHEN** the Tools panel's screen-mode button is activated
- **THEN** a menu lists Standard, Full Screen With Menu Bar, and Full Screen with the active mode checked, and choosing an entry switches the frame to that mode

### Requirement: Status bar readouts

The system SHALL show the active document's magnification and selected readout
in a status bar, along with a tool-hint field, and SHALL expose a view-options
popup from the status bar for selecting which readout is displayed. The popup
SHALL list, in order, Document Sizes, Document Profile, Document Dimensions,
Measurement Scale (when the Extended edition is active), Scratch Sizes,
Efficiency, Timing, Current Tool, 32-bit Exposure, Save Progress, Smart
Objects, and Layer Count, with the active readout checked. Document Sizes SHALL
show `Doc: <used>/<limit>` and Document Dimensions SHALL show
`<width> px x <height> px (<ppi> ppi)`. When no document is open the status bar
SHALL show no readouts and no tool hint — only its background — and SHALL show
them again once a document opens. The status bar SHALL use a small left padding
and SHALL NOT draw the right-side size-grip corner triangle. The status-bar
magnification readout and any zoom control SHALL show the same value in the same
format. While a Free Transform, Skew, Distort, or Perspective session is active
the status bar SHALL also show an action readout naming it (`Free Transform in
progress`, `Skew in progress`, `Distort in progress`, or `Perspective in
progress`); the readout SHALL clear when the session commits or cancels.

#### Scenario: Magnification and size shown

- **WHEN** a document is displayed
- **THEN** the status bar shows the current magnification and document size

#### Scenario: View options popup

- **WHEN** the status-bar options control is activated
- **THEN** a popup lists the selectable readouts and the chosen readout is displayed

#### Scenario: View options popup lists the readouts [las_status_readout_menu]

- **WHEN** the status-bar options control is activated
- **THEN** a popup lists the document readouts in order and the chosen readout is displayed

#### Scenario: Document dimensions include PPI [las_status_readout_dimensions]

- **WHEN** Document Dimensions is chosen for a document
- **THEN** the status bar shows `<width> px x <height> px (<ppi> ppi)` using the document's resolution

#### Scenario: No document shows an empty status bar [las_status_empty]

- **WHEN** no document is open
- **THEN** the status bar shows no magnification, size, or tool-hint text, only its background, and restores them when a document opens

#### Scenario: No corner size grip [las_status_no_grip]

- **WHEN** the status bar is shown
- **THEN** it draws no right-side size-grip corner triangle and uses a small left padding

#### Scenario: A transform session names its action [las_status_action]

- **WHEN** `Edit > Transform > Skew` begins a session
- **THEN** the status bar shows `Skew in progress` until the session commits or cancels

### Requirement: CS6-style chrome styling

The system SHALL style the application chrome (menu bar, options bar, Tools
panel, panel docks and their tabs and title bars, status bar, tool buttons, and
scrollbars) with a CS6-style dark stylesheet driven by the same brightness ramp
as the palette, and SHALL rebuild the stylesheet when the brightness level
changes. The bar chrome SHALL be a low-contrast dark surface distinct from the
document canvas, and panel tabs SHALL be flat with a distinctly highlighted
active tab. The Tools toolbar and the normal and compact widget panels SHALL
draw a darker grey border from the shared theme, and a widget SHALL use the same
colour scheme and style whether docked, shown in a compact flyout, or floating.
The document tab strip SHALL draw a dark grey border on its right side and SHALL
NOT draw an extra top border, because the options bar above it already draws a
dark grey bottom border. Every new rule SHALL be scoped to the panel family and
the document tab strip so the rest of the chrome is unaffected.

#### Scenario: Chrome is styled at startup

- **WHEN** the frame is shown
- **THEN** the dock tabs, dock title bars, tool buttons, menu bar, and status bar use the dark stylesheet rather than unstyled Fusion defaults

#### Scenario: Brightness restyles the chrome

- **WHEN** the brightness level changes with `Shift+F1` or `Shift+F2`
- **THEN** the stylesheet is regenerated for the new level and the chrome colours change

#### Scenario: Panels draw the darker grey border [m44_panelborder]

- **WHEN** the Tools toolbar and a normal- or compact-mode widget panel are shown
- **THEN** each draws a darker grey border from the shared theme

#### Scenario: The document tab strip has only a right border [m44_filebar]

- **WHEN** the document tab strip is inspected
- **THEN** it draws a dark grey border on its right side and no extra top border

#### Scenario: A widget looks the same in all three presentations [m44_popupstyle]

- **WHEN** the same widget is docked, shown in a compact flyout, and floating
- **THEN** all three present the same background, borders, and tab-bar styling

### Requirement: Default dock grouping and canvas colour

The system SHALL present the default workspace with the right-hand panels
hosted by the `PanelColumn` in the authentic CS6 Essentials two-column layout:
a wider main right-hand column with the groups **Color, Swatches**;
**Adjustments, Styles**; and **Layers, Channels, Paths**, and a narrower
secondary right-hand column collapsed to icons holding **History** and
**Properties**. The central area SHALL be a horizontal splitter hosting an
ordered set of `PanelColumn`s around the document tab area: zero or more columns
to the left of the document tabs and zero or more to the right, with the document
tabs keeping the stretch. A `PanelColumn` SHALL be creatable dynamically by a
drop and removed when emptied. The document canvas SHALL use the CS6 dark canvas
colour, and the document tab strip SHALL be styled to match the chrome. Panel
`objectName`s SHALL remain stable so the persisted session layout keeps working.
The Tools panel SHALL remain a left/right dock separate from the columns.

#### Scenario: Panels form the CS6 Essentials groups

- **WHEN** the frame starts with a fresh session
- **THEN** Color and Swatches share a group, Adjustments and Styles share a
  group, Layers, Channels, and Paths share a group, and a secondary iconic
  column holds History and Properties

#### Scenario: Existing panel behaviour is unchanged

- **WHEN** a panel is shown or hidden from the `Window > Panels` menu
- **THEN** its visibility toggles as before, including the grouped panels

#### Scenario: Canvas matches the chrome

- **WHEN** the frame is shown
- **THEN** the document view background is the CS6 dark canvas colour

#### Scenario: The document tabs keep the stretch [m43_newcolumn]

- **WHEN** a new panel column is created on either side
- **THEN** the document tab area keeps the stretch and the new column takes only
  its own width

### Requirement: Canvas transparency checkerboard

The document canvas SHALL draw a two-tone checkerboard behind the document image,
clipped to the document rect, so that any pixel with alpha less than 255 reveals
it. A fully transparent document SHALL show the checkerboard, and the
checkerboard SHALL NOT be drawn outside the document rect. The canvas SHALL NOT
substitute an opaque backdrop for a document whose bottom layer is a Background:
a visible Background covers the checkerboard through its opaque pixels, and
hiding the Background SHALL reveal the checkerboard.

#### Scenario: A transparent document reveals both checker tones

- **WHEN** a fully transparent document is displayed on the canvas
- **THEN** pixels inside the document rect show the two checkerboard tones and
  pixels outside the document rect show the canvas colour

#### Scenario: Opaque content covers the checkerboard

- **WHEN** a document region is fully opaque
- **THEN** that region shows the document pixels and the checkerboard is not
  visible through it

#### Scenario: Hiding the Background reveals the checkerboard [app_shell_hidden_background]

- **WHEN** a document with a visible Background layer has that Background's visibility toggled off
- **THEN** the document rect shows the transparency checkerboard instead of an opaque canvas backdrop

### Requirement: Canvas clips content to the document bounds

The canvas SHALL clip the composited document and the live move preview to the
document rect, and content outside the canvas SHALL NOT be drawn.

#### Scenario: A layer preview dragged outside the document is cropped

- **WHEN** the move preview draws a layer whose position puts part of it outside
  the document rect
- **THEN** the part inside the document rect shows the layer and the part outside
  shows the canvas colour

### Requirement: Checkerboard is screen-space and document-anchored

The checkerboard cell size SHALL be constant in screen space, independent of
zoom, and the checkerboard SHALL be anchored to the document origin so that
panning does not move the pattern relative to the document.

#### Scenario: Zoom does not change the cell size

- **WHEN** the canvas zoom changes
- **THEN** the checkerboard cell size in screen pixels stays the same

#### Scenario: Panning does not shift the pattern

- **WHEN** the canvas is panned
- **THEN** the checkerboard stays aligned to the document origin rather than to
  the viewport

### Requirement: Toolbox catalogue and flyout groups

The system SHALL define a frozen toolbox catalogue of the CS6 tools in
single-column flyout slots, and SHALL show every catalogue tool, implemented or
not, in its slot's flyout. The catalogue MAY retain the Object (3D) and Camera
tool entries — the enum and table stay stable — but the Tools panel SHALL NOT
present their slots, so the panel shows 21 slots. Each catalogue entry
SHALL carry a stable asset id, a display label, a shortcut (or none), its flyout
group and slot, whether it is implemented, a `Qt::CursorShape` fallback, and a
cursor hotspot. The toolbox SHALL present one button per slot, SHALL mark a slot
with more than one member with a corner triangle, and SHALL reveal the slot's
members on hold (with `Alt`-click or the slot shortcut cycling the enabled
members). The slot's visible tool SHALL be its last-used member. A tool that is
not implemented SHALL be shown disabled with the tooltip `<label> — not
implemented yet`. The 10 implemented tools SHALL keep their existing shortcut,
checked state, cursor, and canvas behaviour.

#### Scenario: The catalogue is complete

- **WHEN** the toolbox catalogue is enumerated
- **THEN** it retains every CS6 tool including Object (3D) and Camera, while the
  Tools panel presents 21 slots with exactly 10 marked implemented

#### Scenario: The 3D and Camera slots are absent [las_no_3d_camera]

- **WHEN** the toolbox's presented slots are inspected
- **THEN** no Object (3D) or Camera slot or button is present, although the
  catalogue retains their entries

#### Scenario: A slot with hidden tools reveals them

- **WHEN** the user holds the mouse on a slot whose group has more than one member
- **THEN** a flyout lists every member of that group

#### Scenario: An unimplemented tool is visible but disabled

- **WHEN** the flyout of a group containing a tool with no engine is opened
- **THEN** that tool's entry is disabled and its tooltip is `<label> — not implemented yet`

#### Scenario: An implemented tool is selected from a flyout

- **WHEN** the user picks an implemented tool from a flyout
- **THEN** that tool becomes active and the slot shows its icon as the last-used member

#### Scenario: Cycling a slot's enabled members

- **WHEN** the user `Alt`-clicks a slot, or presses `Shift` plus the slot's shortcut
- **THEN** the active tool advances to the next enabled member of that group, wrapping deterministically

#### Scenario: Implemented tools behave as before

- **WHEN** an implemented tool is activated by shortcut or by clicking its button
- **THEN** it is marked active, its cursor is applied, and its options bar is shown, exactly as before this change

### Requirement: Tools panel is a standalone dock

The Tools panel SHALL be hosted as an atomic column — a tabless, ungroupable
`PanelColumn` variant — and SHALL NOT be a `QDockWidget` in the main-window dock
areas. It SHALL support being moved and floated as a frameless `Qt::Tool`
top-level window parented to (transient for) the main window, and SHALL NOT be
grouped with other panels in a tab group. A drag or drop that would combine the
Tools panel with a widget panel or group SHALL NOT tabify or merge them. When
floated it SHALL size to the minimum its content needs, SHALL offer no resize
grip, and SHALL be a frameless `Qt::Tool` top-level window — no title bar, no
window decorations, and no taskbar entry — that may be moved outside the main
window, its movement clamped to the available screen geometry, rather than an
operating-system window with a frame. The panel's column header SHALL remain
draggable so the column can be moved and floated. The panel's content size SHALL
be fixed along the column's major axis: a fixed content width in both one- and
two-column modes. Dragging the column separator SHALL NOT resize it: the
separator handle beside the docked Tools column SHALL be disabled so no resize
drag is offered, the docked column's width range SHALL be pinned to its content
width (minimum equal to maximum) so no splitter layout pass or stray resize can
change it either, and the disabled handle state SHALL be re-applied whenever the
column is re-inserted into the splitter. Changing the tool grid between one and
two columns SHALL re-fit a floating Tools overlay to the new content size on both
axes, so the two-column grid is not clipped by a one-column-wide overlay. The
panel SHALL be placeable on either side of any widget panel or column, wherever
the columns are placed, through the same column drop grammar and the same single
insertion indicator the widget columns use, without breaking the fixed-size rule
or the no-tabification contract.

#### Scenario: The panel is an atomic column, not a dock [las_tools_column]

- **WHEN** the frame is built
- **THEN** the Tools panel is a tabless `PanelColumn` variant with no tab bar and
  no `PanelGroup`, and no Tools `QDockWidget` exists

#### Scenario: The panel floats as a frameless tool window [las_tools_inwindow_float]

- **WHEN** the Tools column is dragged out of the workspace
- **THEN** it floats as a frameless `Qt::Tool` top-level window parented to the
  main window, movable outside the main window and clamped to the screen, and can
  be re-placed

#### Scenario: The floating overlay hugs its content height [m42_tools]

- **WHEN** the Tools column floats in-window
- **THEN** its height is the minimum its content needs and it does not expand to
  fill the window

#### Scenario: The floating height cannot be dragged [m44_toolsfloat]

- **WHEN** a resize is attempted on the floating Tools column
- **THEN** it keeps its fixed content height and does not change

#### Scenario: Tabification is refused [m40_dock]

- **WHEN** the Tools column is dragged onto another panel's tab bar
- **THEN** it does not become a tab in that group and no insertion indicator is
  shown for the forbidden combination

#### Scenario: The width cannot be dragged [m43_tools]

- **WHEN** the column separator beside the Tools column is dragged
- **THEN** the Tools column's width does not change and stays at its content
  width

#### Scenario: The separator handle beside Tools is disabled [tpc_docked_separator_disabled]

- **WHEN** the frame is built or a panel session is applied
- **THEN** the splitter handle adjacent to the docked Tools column is disabled,
  so no separator drag can resize the toolbar

#### Scenario: The docked Tools width range is pinned [tpc_docked_width_pinned]

- **WHEN** the docked Tools column has been laid out
- **THEN** its minimum width equals its maximum width and equals the content
  width, so no splitter layout pass or stray resize can change it

#### Scenario: A floating Tools overlay re-fits on a mode flip [tpc_float_refit_on_mode_flip]

- **WHEN** the floating Tools column's header toggle changes the tool grid from
  one to two columns
- **THEN** the overlay grows to the two-column content width and shrinks in
  height to the new content minimum, so the grid is not clipped

#### Scenario: The panel is placed beside a widget column [m45_tools_beside_column]

- **WHEN** the floating Tools column is dragged to a side of a widget column,
  including the left of a right-hand column or between two columns
- **THEN** the single blue indicator marks that boundary and the panel is placed
  there without being tabified and without losing its fixed content width

### Requirement: Menu bar is not overlaid

The application shell SHALL keep the menu-bar row clear of every other widget: no
toolbar, dock title bar, floating overlay, or stray child widget SHALL be drawn
over the menu bar. A persisted layout that no longer matches the current chrome
SHALL be discarded rather than restoring a widget over the menu bar.

#### Scenario: Nothing overlays the menu bar [m42_menubar]

- **WHEN** the frame is shown in its default and restored arrangements
- **THEN** no child widget's global geometry intersects the menu-bar row and only
  the menu bar is drawn there

#### Scenario: A stale layout is discarded [m42_menubar]

- **WHEN** a persisted layout that references chrome no longer present is
  restored
- **THEN** it is discarded in favour of the default arrangement and no widget is
  drawn over the menu bar

### Requirement: Explicit headless mode
The system SHALL provide a `--headless` command-line flag that selects the Qt
offscreen QPA plugin before constructing `QApplication`, so the executable runs
without an X or Wayland display. The flag SHALL take precedence over the
`--self-test` xcb override and SHALL require no external display server. When
`--headless` is given with neither a document argument nor `--self-test`, the
system SHALL run the bridge self-test. `--headless` SHALL NOT force the offscreen
plugin onto `--interop-probe`, which requires a platform Vulkan instance.

#### Scenario: Headless selects the offscreen platform
- **WHEN** the executable is started with `--headless` and `QT_QPA_PLATFORM` is unset
- **THEN** the offscreen QPA plugin is selected before `QApplication` is constructed and the process does not require `DISPLAY` or `WAYLAND_DISPLAY`

#### Scenario: Headless self-test asserts the offscreen platform
- **WHEN** `--headless --self-test` runs
- **THEN** the self-test verifies that the application platform is `offscreen`, prints the self-test summary, and exits 0

#### Scenario: A bare headless run implies the self-test
- **WHEN** `--headless` is given with no document argument and without `--self-test`
- **THEN** the system runs the bridge self-test instead of blocking in the event loop

#### Scenario: An explicitly set platform is respected
- **WHEN** `--headless` is given and `QT_QPA_PLATFORM` is already set in the environment
- **THEN** the environment value is used unchanged

#### Scenario: Wrong platform fails the headless self-test
- **WHEN** the headless self-test runs while the application platform is not `offscreen`
- **THEN** the self-test prints a failure and exits non-zero

### Requirement: Central splitter keeps every pane

The application shell SHALL keep every pane of its central splitter — the
ordered set of left widget columns, the document tab area, and right widget
columns — at or above its minimum size, and SHALL NOT allow a handle drag to
collapse a pane to zero. The splitter SHALL clamp a handle drag at the pane's
minimum size, and a widget column SHALL remain visible at its minimum floor
instead of disappearing. The per-column group splitter SHALL enforce the same
non-collapsible invariant for its panel groups.

#### Scenario: Dragging the central splitter handle cannot hide a pane [m46_center_splitter]

- **WHEN** the central splitter handle is dragged past a widget column's minimum
  width
- **THEN** the column is clamped at its minimum and stays visible rather than
  collapsing to zero

#### Scenario: The group splitter cannot collapse a group to zero [m46_no_collapse]

- **WHEN** a column's group splitter handle is dragged past a panel group's
  minimum height
- **THEN** the group is clamped at its minimum and its tab bar stays visible

### Requirement: Compact group chrome shading

The compact/iconic group container SHALL use the panel surface shade rather than
the darker base shade, and its drag-handle dots SHALL be dark gray, distinct
from the near-white window text, so the dots read as a handle.

#### Scenario: Compact group background and dots [m47_compact_shade]

- **WHEN** the compact strip is built
- **THEN** each group container uses the panel surface shade and its drag dots
  render in dark gray

### Requirement: Empty document area keeps its workspace space

When the frame is shown with no document open the document pane SHALL stay in
the central splitter with a minimum width and the splitter stretch, so the
widget columns can never absorb the workspace and the splitter keeps a grabbable
handle between the workspace and each adjacent column. Only the empty tab strip
SHALL be hidden; the pane itself SHALL remain visible and SHALL become the
workspace background. The visibility SHALL be driven from the shared
`frame.cpp::refresh` funnel so every path that changes the document set (create,
open, import, close, close all, restore) takes the same branch. When a document
exists the strip SHALL be shown and the pane SHALL host the canvas as before.

#### Scenario: No document keeps the workspace space [las_empty_pane]

- **WHEN** the frame starts with no document open
- **THEN** the document pane is visible with at least its minimum width, the
  widget columns together take less than the splitter width, an empty tab strip
  is not drawn, and the splitter exposes a handle between the workspace and each
  adjacent column

#### Scenario: The first document reveals the tab strip [las_empty_pane_show]

- **WHEN** a document is created or opened with no document previously open
- **THEN** the document tab strip is shown in the pane and hosts the new canvas

#### Scenario: Closing the last document hides the strip again [las_empty_pane_hide]

- **WHEN** the last open document is closed
- **THEN** the tab strip is hidden again through the same refresh path while the
  pane keeps its workspace space

#### Scenario: An icon column keeps its strip against the workspace [las_icon_workspace]

- **WHEN** a widget column is in icon mode beside the workspace
- **THEN** the column keeps its fixed strip width and the workspace, not the
  column, absorbs the splitter slack

### Requirement: Docked or pane-hosted Tools panel content is top-aligned

The content body of the Tools panel SHALL fill the height the dock is given and
SHALL start at the top while the panel is docked in a left or right dock area or
hosted as a central-splitter pane, so the slot column begins directly below the
custom title bar. The body SHALL expand vertically rather than taking its fixed
content height and being centred in the taller dock. Only a floating panel SHALL
keep the body at its fixed content height.

#### Scenario: The content fills and starts at the top [las_tools_top_align]

- **WHEN** the Tools panel is hosted as a central-splitter pane or docked and the
  frame is taller than the panel's content
- **THEN** the content body's height equals the space below the title bar and its
  top edge sits at the title bar's bottom, not centred in the dock

### Requirement: Tools column fills its column height

The Tools column SHALL fill its column height while it is hosted in the
workspace, and its content minimum SHALL NOT force the main window's central
workspace shorter than the window. Only the in-window floating overlay SHALL pin
its height to the content it needs; re-placing a floating column into the
workspace SHALL release the pinned height and floating it again SHALL re-pin it.
The floating pinned height SHALL NOT be drag-resizable.

#### Scenario: The column fills its column height [las_tools_free_height]

- **WHEN** the Tools column is hosted in the workspace
- **THEN** the column fills the height it is given, the central splitter keeps
  its height, and the document pane fills the splitter

#### Scenario: Floating pins and re-placing releases [las_tools_float_height]

- **WHEN** the Tools column is floated in-window and then re-placed into the
  workspace
- **THEN** the floating overlay is pinned to its content height and the
  re-placed column is free to fill its column height again

### Requirement: Menu bar uses the native macOS menu bar

On macOS the application shell SHALL present its menus through the native
system-wide menu bar rather than drawing a menu bar inside the window, and SHALL
NOT disable native menu-bar use. On platforms without a native menu bar the
shell SHALL draw the menu bar inside the window. Entering a screen mode SHALL NOT
change which of these two presentations is in effect. The explicit menu
hierarchy SHALL be preserved: submenu actions SHALL opt out of macOS menu-role
relocation so the Preferences submenu remains under Edit on every platform.

#### Scenario: The native bar is used on macOS

- **WHEN** the frame is shown on macOS
- **THEN** the window's menu bar reports that it is the native menu bar and no
  menu bar is drawn inside the window frame

#### Scenario: The in-window bar is used elsewhere

- **WHEN** the frame is shown on a platform without a native menu bar
- **THEN** the window's menu bar is drawn inside the window frame

#### Scenario: Screen modes keep the platform presentation

- **WHEN** the frame enters or leaves Full Screen With Menu Bar and Full Screen
  modes on macOS
- **THEN** the menu bar continues to be presented by the system, and the shell
  does not switch to an in-window menu bar

#### Scenario: Application-menu roles are honoured on macOS

- **WHEN** the menus containing the About and Quit commands are built on macOS
- **THEN** those entries are eligible for placement in the macOS Application
  Menu through the platform's menu-role merging

#### Scenario: Edit > Preferences stays in the Edit menu [native_pref_menu]

- **WHEN** the menu bar is built
- **THEN** Edit contains the Preferences submenu and its menu action is not relocated to the Application Menu

### Requirement: Detected watermark indicator

A document whose watermark has been read SHALL show a copyright symbol in its
title, as `docs/02-ui-ux/application-frame.md` specifies. The indicator SHALL be
per document and transient: it is set when Read Watermark decodes a payload on
that document and is absent while no watermark has been detected.

#### Scenario: A detected watermark marks the document title [dw_title]

- **WHEN** Read Watermark decodes a payload on a document
- **THEN** that document's title (its tab, float-window, or tile label) carries a
  copyright symbol

#### Scenario: An undetected watermark leaves the title plain [dw_title_plain]

- **WHEN** Read Watermark finds no watermark, or a document has never been read
- **THEN** its title carries no copyright symbol

### Requirement: Building the main window applies the theme once

Constructing the main window SHALL apply the interface theme for the restored
family and brightness level after the restored UI scale and the application
font are in effect, and before the window creates its menus, panels and tool
controls, so those widgets are built under the final style rather than
re-polished by a later theme change. Applying
the theme SHALL leave the application untouched when the application's current
style is the theme's style and its current palette and style sheet already
equal the ones the theme would install for the requested family, brightness
level and UI scale. The comparison SHALL be made against the application's
current state, so a palette or style sheet changed outside the theme is
replaced by the next theme application. A change of family, brightness level
or UI scale SHALL still apply the theme immediately. After construction, the
application palette and style sheet SHALL equal the ones a theme application
with the restored settings produces, and the fonts the window sets explicitly
on its document tab bar and status bar while it is built SHALL still be in
effect.

#### Scenario: a second window does not re-apply an unchanged theme [las_theme_idempotent]

- **WHEN** a second main window is constructed in the same process with the same restored family, brightness level and UI scale
- **THEN** the application style object, palette and style sheet are not replaced and the icon cache generation does not advance

#### Scenario: a brightness change still applies [las_theme_change_applies]

- **WHEN** the brightness level of a shown window is stepped from a level below the highest
- **THEN** the theme is applied with the new level, the icon cache generation advances, and the application palette changes

#### Scenario: the chrome is built under the restored theme [las_theme_before_chrome]

- **WHEN** the main window is constructed with a restored light family and a non-default brightness level
- **THEN** the application style sheet is already the restored theme's when the panels and the tool options bar build their contents, and the finished application palette and style sheet equal the ones a theme application with those settings produces

#### Scenario: an outside change does not defeat the next application [las_theme_live_state]

- **WHEN** the theme is applied, the application style sheet is then cleared outside the theme, and the same theme is applied again
- **THEN** the application style sheet equals the theme's style sheet again

#### Scenario: explicit chrome fonts survive construction [las_theme_chrome_fonts]

- **WHEN** the main window has been constructed
- **THEN** the document tab bar and the status bar carry the fonts the window set on them when it built them

### Requirement: Temporary status messages in the status bar

While a temporary status message is displayed the status bar SHALL hide its
readouts and tool-hint field so the message never overprints them, and SHALL
restore them when the message clears, including when a readout refresh runs
while the message is shown. The status bar SHALL paint the temporary message
once, on its own banner, and SHALL NOT also paint the base status-bar message
text.

#### Scenario: A temporary message replaces the readouts [las_status_message_replaces_readouts]

- **WHEN** a temporary status message is shown while a document is open
- **THEN** the magnification, size, backend, view-options, action, and tool-hint readouts are hidden and the message banner intersects no visible readout
- **AND WHEN** the message clears
- **THEN** the readouts return

#### Scenario: A refresh does not bring readouts over a message [las_status_message_survives_refresh]

- **WHEN** a status readout refresh runs (for example a canvas zoom change) while a temporary status message is shown
- **THEN** the readouts stay hidden and the message banner keeps the footer to itself

### Requirement: Tools panel shape and header

The Tools panel SHALL present exactly two layouts: a compact layout with one
column of tool slots and an expanded layout with two columns of tool slots. The
double-arrow control in the panel header SHALL toggle between them, pointing to
the layout it will expand to, and the chosen layout SHALL be persisted.

The panel header SHALL be a CS6-style title row carrying the double-arrow toggle
and a close control, with a full-width `•••` drag grip immediately below the
title row matching the iconic History/Properties panel-group grip. The grip band
SHALL carry vertical padding above and below the dots so they do not hug the
title row or the tool grid. The grip and the title row SHALL both drag the whole
column through
the existing column-move path, including out of the main window as a frameless
`Qt::Tool` overlay. The grip SHALL be present in both layouts and while the
panel is docked or floating.

Neither layout SHALL show a horizontal or vertical scrollbar. When the panel is
docked and the workspace height is smaller than the height the current layout
requires, the panel SHALL remain visible and SHALL clip its content at the
workspace bottom rather than scrolling or hiding. A floating panel SHALL keep
hugging its content.

A floating panel SHALL move freely on the desktop. It SHALL re-dock only when the
pointer is inside the main window and within a narrow band at the workspace's
left or right edge; a point outside the workspace SHALL NOT draw a dock
indicator or re-dock the panel. A floating panel SHALL re-fit its hosted grid
when the layout flips, so both layouts show every tool slot and the footer
without clipping.

The close control SHALL hide the panel, and `Window > Panels > Tools` SHALL show
it again. Both layouts SHALL remain dockable to the left or right of the canvas,
and the existing atomic-column, fixed-width, and no-tabification rules SHALL
continue to hold.

#### Scenario: The compact layout is one column with no scrollbar [tsu_compact]

- **WHEN** the Tools panel is in its compact layout
- **THEN** exactly one column of tool slots is shown, no scrollbar is visible,
  and the header shows the expand double-arrow, the close control, and the
  `•••` grip

#### Scenario: The double-arrow expands to two columns [tsu_expanded]

- **WHEN** the user activates the header double-arrow while the panel is compact
- **THEN** the panel shows two columns of tool slots, keeps the grip and close
  control, shows no scrollbar, and the double-arrow now points back to the
  compact layout

#### Scenario: Flipping a floating panel keeps every tool visible [tsu_float_flip]

- **WHEN** the user flips a floating Tools panel from the expanded layout to the
  compact layout or back
- **THEN** the overlay re-fits to the new grid size and every tool slot and the
  footer stay visible, with no clipping or scrollbar

#### Scenario: The grip drags the panel out of the main window [tsu_grip_drag]

- **WHEN** the user drags the `•••` grip past the edge of the main window
- **THEN** the whole Tools panel follows the pointer as a frameless tool window
  that can sit outside the main window, and it can be re-docked on either side
  of the canvas

#### Scenario: A short workspace clips the panel [tsu_short_window]

- **WHEN** the docked workspace is shorter than the current layout requires
- **THEN** the Tools panel stays visible, clips its content at the workspace
  bottom, and shows no scrollbar

#### Scenario: A floating panel only docks inside the workspace edge [tsu_float_dock_zone]

- **WHEN** the user drags a floating Tools panel to a point outside the main
  window's workspace
- **THEN** no dock indicator is shown and the panel stays floating
- **WHEN** the user drags it into the workspace's left or right edge band
- **THEN** the dock indicator is shown and releasing there re-docks it on that
  side

#### Scenario: The close control hides and the Window menu restores [tsu_close]

- **WHEN** the user activates the header close control
- **THEN** the Tools panel hides, and invoking `Window > Panels > Tools` shows it
  again in the layout it had before

### Requirement: Closing a status message banner

Every temporary status message banner SHALL carry a close control at its right
end. A left click on the control SHALL clear the message, whatever its timeout,
and the footer readouts SHALL return as they do when a message expires. A click
on the banner outside the control SHALL leave the message shown. The message
text SHALL NOT be painted under the control.

#### Scenario: The close control dismisses a persistent message [las_status_message_close]

- **WHEN** a status message with no timeout is shown while a document is open and the user clicks the banner's close control
- **THEN** the message clears and the magnification, size, backend, view-options, and tool-hint readouts are visible again

#### Scenario: A click beside the close control keeps the message [las_status_message_close_miss]

- **WHEN** a status message is shown and the user clicks the banner's text, away from the close control
- **THEN** the message is still shown

### Requirement: Menu-bar corner buttons with a native menu bar

The theme toggle and the Discord and GitHub link buttons SHALL sit in the
in-window menu bar's top-right corner. When the menu bar is the native
system-wide bar, which draws no corner widget, they SHALL sit on the Options
bar's right edge, immediately left of the workspace switcher, without
overlapping it.

#### Scenario: Buttons follow the menu-bar presentation [menu_corner_buttons_home]

- **WHEN** the frame is shown
- **THEN** with an in-window menu bar the buttons are its top-right corner widget, and with the native menu bar they are hosted by the Options bar

#### Scenario: Corner button icons follow the UI size [menu_corner_icons_scale]

- **WHEN** the UI size changes to 150%
- **THEN** the theme button's icon is the scaled 16 px size wherever the buttons are hosted

#### Scenario: The Options bar places them beside the switcher [options_bar_trailing_widget]

- **WHEN** the Options bar is given a trailing widget
- **THEN** the widget is shown inside the Options bar and ends left of the workspace switcher

### Requirement: Native menu icons follow the system appearance

On macOS the menu command icons SHALL be mask icons, so the native menu draws
them as template images tinted for the system menu's appearance rather than
the Pictura theme. Other platforms SHALL keep the theme-tinted icons.

#### Scenario: Menu icons are templates on macOS [menu_icons_template]

- **WHEN** the menus are built
- **THEN** a menu command icon such as About's is a mask icon on macOS and not elsewhere

### Requirement: Floating toolbar leaves the document window key on macOS

On macOS a floating Tools panel that is its own window SHALL refuse key-window
status, so choosing a tool there leaves the document's window key and the
canvas keeps updating its hover cursor (Cocoa applies a hover cursor only in
the key window). Other platforms SHALL keep the panel's focus behavior.

#### Scenario: The floating toolbar cannot become key [floating_toolbar_no_key]

- **WHEN** the Tools panel is floated as its own window on macOS
- **THEN** it does not accept focus and its native window cannot become the key window, while on other platforms its focus behavior is unchanged

### Requirement: UI size control in the native macOS menu

Under the cocoa platform the Window menu SHALL present the UI size readout and
its Enlarge, Decrease, and Reset commands as native menu rows, refreshed each
time the menu opens, rather than as an embedded widget row; an open native menu
neither redraws nor reliably clicks a hosted widget. Other platforms SHALL keep
the in-menu stepper row.

#### Scenario: The UI size rows are native on macOS [native_menu_ui_size_rows]

- **WHEN** the Window menu is built and a UI size command runs
- **THEN** under cocoa the readout and the commands are menu rows and the readout shows the new size when the menu opens, while elsewhere the stepper row replaces them

### Requirement: The toolbar re-fits a UI size change

A UI size change SHALL re-fit the Tools panel to its resized tool grid: a
floating Tools panel SHALL hug the grid at the new size, neither clipping it nor
keeping an empty strip beside it, and a docked Tools pane SHALL narrow to the
grid when it shrinks. A floating Tools panel SHALL be fixed to its grid's size
and SHALL NOT be resizable by dragging its edge. A relaunch at a UI size other than 100% SHALL build the
Tools panel header at that size, so a restored floating Tools panel hugs its
grid.

#### Scenario: The floating toolbar cannot be widened [floating_toolbar_fixed_size]

- **WHEN** the Tools panel floats as its own window
- **THEN** its minimum and maximum sizes are equal to the tool grid's size and its native window is not user-resizable

#### Scenario: Docked and floating toolbars follow the UI size [toolbar_ui_scale_refit]

- **WHEN** the UI size changes with the Tools panel docked, and again with it floating
- **THEN** the docked pane narrows to the smaller grid, the floating panel's width matches the grid at 125% and at 80%, and after a relaunch at 80% the restored floating panel still matches it

### Requirement: Panel text follows the bundled font and the UI size

Every widget class SHALL use the bundled UI font at the current UI size, even
where the platform theme registers its own font for that class (Cocoa gives
labels, buttons, and item views a 13 pt system face). The override SHALL hold
after the theme is re-applied. Every panel group's tab bar, docked, floating,
or shown from the icon strip, SHALL take the scaled tab font whenever the
application font changes, so its labels do not elide against a stale font.

#### Scenario: Platform class fonts follow the UI size [platform_class_fonts]

- **WHEN** the UI size is 100% and then 75%
- **THEN** the label, push button, check box, item view, and tool button class fonts are the bundled family at the application font's pixel size, and a Properties label uses that size

#### Scenario: Floating panel tabs follow the UI size [floating_panel_tabs_scale]

- **WHEN** a panel is torn off into a float and the UI size changes to 75%
- **THEN** the float's tab bar font is the scaled tab size and every tab is wider than its label

#### Scenario: A group outside any column follows the font [detached_group_tabs_scale]

- **WHEN** a panel group that no column rescales exists and the UI size changes from 100% to 75%
- **THEN** its tab bar font is the scaled tab size and its tab is wider than its label

### Requirement: Properties transform fields sit beside their labels

In the Properties panel's Transform section, each W, H, X, Y, and Angle field
SHALL keep its natural width within its grid column, so its value box sits
directly after its label rather than being pushed away by spare width.

#### Scenario: Transform fields keep their natural width [properties_fields_hug_labels]

- **WHEN** the Pixel Layer properties page is shown wider than its fields
- **THEN** the W and X fields are exactly their size hints wide

### Requirement: Panel drags end on any mouse release

A panel or panel-group drag SHALL end, and its drop SHALL be committed, when
the left mouse button is released anywhere in the application, including over
a window other than the one the drag started in, and when a later mouse event
shows the button is no longer held. The dragged panel SHALL then return to
full opacity.

#### Scenario: A release over another window ends the drag [panel_drag_release_elsewhere]

- **WHEN** a floating panel is dragged by its header and the release reaches the main window instead
- **THEN** the drag ends, the float stays where it was dropped, and its opacity is back to 100%

### Requirement: Panel menus start Preset Manager after the menu closes

A Swatches or Tool Presets panel menu command that opens the Preset Manager
SHALL open it only after the panel menu has closed, never inside the menu's
own event loop, so the panel menu opens again once the dialog, and any file
dialog it showed, have closed.

#### Scenario: Preset Manager opens after the panel menu returns [panel_menu_preset_manager_deferred]

- **WHEN** the Swatches panel runs its Preset Manager command twice, closing the dialog each time
- **THEN** the dialog appears both times, and never while the command call is still running

### Requirement: A click on a blocked frame surfaces its dialog

While a dialog run through the shell's dialog runner blocks the frame's input,
a mouse press on the frame SHALL bring that dialog forward and activate it,
as a modal dialog would. Input the runner allows through to the frame's canvas
— eyedropper sampling, refinement brush strokes, and canvas navigation —
SHALL keep the dialog forward and active as well. On macOS the runner SHALL
attach the dialog as a normal-level native child window above the parent frame
so activating the parent cannot reorder the dialog behind it. The Preset
Manager SHALL re-activate itself when its open or save file dialog closes.

#### Scenario: A blocked click brings the dialog back [blocked_click_raises_dialog]

- **WHEN** the Preset Manager is open, the frame takes activation, and the user clicks the frame
- **THEN** the Preset Manager becomes the active window again

#### Scenario: Canvas sampling keeps the dialog above the frame [canvas_sampling_keeps_dialog_above]

- **WHEN** the Color Picker is open, the frame takes activation, and the user clicks the canvas with the eyedropper sampler armed
- **THEN** the canvas sample reaches the picker and the picker becomes the active window again

#### Scenario: The dialog is a native child above the frame [dialog_native_child_above_frame]

- **WHEN** a dialog runs through the shell's dialog runner on macOS with a parent frame
- **THEN** the dialog is a normal-level native child window of the parent frame

### Requirement: Status message banner hugs its message

A temporary status message banner SHALL be only as wide as its message needs:
its width SHALL be the single-line text width plus the banner padding and the
close control, clamped to the width available in the status bar. A message
that fits SHALL NOT be elided; a message wider than the available width SHALL
be elided within the clamped banner. The banner SHALL stay left-aligned at its
existing inset.

#### Scenario: A short message hugs its text [las_status_message_banner_hugs_text]

- **WHEN** a short temporary status message is shown in the status bar
- **THEN** the banner is narrower than the status bar, fits the full text without eliding it and the close control, and a longer message produces a wider banner

#### Scenario: A long message clamps to the footer [las_status_message_banner_clamps]

- **WHEN** a temporary status message is wider than the status bar
- **THEN** the banner is clamped to the available footer width and the message is elided inside it

### Requirement: Interface theme with brightness levels and number field

The system SHALL apply a dark application theme through a single `Theme` unit as
the source of truth, and SHALL offer four interface brightness levels applied at
runtime. Brightness SHALL step down and up with `Shift+F1` and `Shift+F2`, and
the selected level SHALL persist across restart. The General preferences pane
SHALL present Brightness as a numeric spin box with up and down arrows, aligned
on the left with the other General fields; stepping or typing a value SHALL
apply and persist the selected level.

#### Scenario: Theme applies at startup
- **WHEN** the frame is shown
- **THEN** the frame chrome uses the dark theme rather than the platform default

#### Scenario: Brightness shortcut steps the level
- **WHEN** `Shift+F2` is pressed
- **THEN** the interface brightness increases by one level and is reflected immediately

#### Scenario: Brightness persists
- **WHEN** the brightness level is changed and the application restarts
- **THEN** the selected level is restored

#### Scenario: Brightness number field steps and aligns [brightness_pref_field]
- **WHEN** the General preferences pane is opened and the Brightness spin box arrows or value are used
- **THEN** the number field shows the selected level with up and down arrows, its left edge aligns with the other General fields, the shell restyles, and the level persists
