# Spec Delta: ui/application-shell

## ADDED Requirements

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
as a modal dialog would. The Preset Manager SHALL re-activate itself when its
open or save file dialog closes.

#### Scenario: A blocked click brings the dialog back [blocked_click_raises_dialog]

- **WHEN** the Preset Manager is open, the frame takes activation, and the user clicks the frame
- **THEN** the Preset Manager becomes the active window again

