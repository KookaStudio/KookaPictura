# ui/preference-panes Specification

## Purpose
Defines the settings on the General, Interface, File Handling, Units & Rulers and Guides, Grid & Slices panes of the Preferences dialog, how they are stored, and what each one changes in the application.

## Requirements

### Requirement: Pane settings persist and apply at once

Every setting in this capability SHALL be stored in the preferences store, SHALL take effect in the open windows without a restart, and SHALL be restored on the next start. A stored value outside a setting's range SHALL be clamped or replaced by its default.

#### Scenario: The added settings survive a restart [pane_settings_persist]

- **WHEN** the added settings are changed in the dialog and a new window is created from the same profile
- **THEN** the store reads back every changed value and the new dialog shows them

#### Scenario: Out-of-range values are repaired [pane_settings_normalize]

- **WHEN** the preferences file holds an out-of-range recent-file count, type unit, transformation-values position or preset resolution
- **THEN** each reads back as a valid value

### Requirement: The menu opens every filled pane

`Edit > Preferences` SHALL offer General, Interface, File Handling, Units & Rulers and Guides, Grid & Slices as enabled commands, and each SHALL open the Preferences dialog on its pane.

#### Scenario: Open each pane from the menu [pane_menu_entries]

- **WHEN** the user picks each of the five commands from `Edit > Preferences`
- **THEN** the command is enabled and the dialog shows the pane it names

### Requirement: General pane options

The General pane SHALL offer `Export Clipboard` (on by default), `Zoom With Scroll Wheel` (on by default), `Zoom Clicked Point To Center` (off by default), `Beep When Done` (off by default), `Dynamic Color Sliders` (on by default) and a `Reset All Warning Dialogs` button. While Export Clipboard is off, Copy, Cut and Copy Merged SHALL leave the system clipboard unchanged and a following paste SHALL use the copied pixels. While Beep When Done is on, the system beep SHALL sound once after an operation that ran long enough to show its progress window, or after a background save of that length, and SHALL NOT sound after a cancelled one; operations that follow each other directly SHALL share one beep. While Dynamic Color Sliders is on, the colour field and ramp SHALL be redrawn for the current colour during a drag; while it is off, they SHALL keep their colours until the mouse button is released. The button SHALL bring back every message suppressed with "Don't show again", and SHALL be enabled only while one is suppressed.

#### Scenario: Export Clipboard off keeps the copy inside Pictura [pane_export_clipboard]

- **WHEN** Export Clipboard is off, the system clipboard holds another image, and a layer selection is copied and pasted
- **THEN** the system clipboard still holds that image and the paste adds the copied pixels

#### Scenario: Warnings come back [pane_reset_warnings]

- **WHEN** a warning is suppressed and Reset All Warning Dialogs is clicked
- **THEN** every suppressible warning is enabled in the store and the button becomes disabled

#### Scenario: Long operations beep when they end [pane_beep_when_done]

- **WHEN** a long job ends with Beep When Done off, then on, and then a short job and a cancelled long job end
- **THEN** only the long job that finished with the setting on schedules a beep

#### Scenario: Color sliders freeze during a drag [pane_dynamic_sliders]

- **WHEN** the hue ramp of the Color panel is dragged with Dynamic Color Sliders on, then off
- **THEN** the colour field follows the hue during the first drag, and during the second it changes only when the button is released

### Requirement: Interface pane options

The Interface pane SHALL offer a canvas colour for Standard Screen Mode, Full Screen With Menu Bar and Full Screen, each with Default, Black, Dark Gray, Medium Gray, Light Gray and Custom choices; `Show Tool Tips` (on by default); `Enable Text Drop Shadows` (off by default); and `Show Transformation Values` with Never, Top Left, Top Right, Bottom Left and Bottom Right (the default). Default SHALL mean the theme's workspace shade in Standard, 50% gray in Full Screen With Menu Bar and black in Full Screen. The value shown beside the pointer during a drag SHALL be drawn on the chosen side, inside the canvas, or not at all for Never. While Enable Text Drop Shadows is on, the labels in panels SHALL be drawn with a white edge; text outside panels SHALL NOT change.

#### Scenario: Each screen mode has its own canvas colour [pane_canvas_colors]

- **WHEN** different canvas colours are chosen for the three screen modes and the modes are entered in turn
- **THEN** the canvas shows each mode's colour, and Default restores the automatic one

#### Scenario: Tool tips can be turned off [pane_tool_tips]

- **WHEN** Show Tool Tips is off and the pointer rests on a control that has a tool tip
- **THEN** no tool tip appears, and one appears after the setting is turned on again

#### Scenario: Transformation values follow the chosen side [pane_transformation_values]

- **WHEN** a drag shows its value for each position and for Never
- **THEN** the value box lies on that side of the pointer, and Never draws none

#### Scenario: Panel labels gain a white edge [pane_text_shadows]

- **WHEN** Enable Text Drop Shadows is turned on, then off
- **THEN** a panel label gains lighter pixels and returns to its first look, and a label outside the panels never changes

### Requirement: File Handling pane options

The File Handling pane SHALL offer `Save As To Original Folder` (on by default), `File Extension` with Use Lower Case (the default) and Use Upper Case, and `Recent File List Contains` with 0 to 100 files (20 by default). Save As and Save a Copy SHALL open in the document's own folder while the first is on, and in the last used folder with the document's name while it is off. Save As and Save a Copy SHALL write a known image extension in the chosen case and SHALL propose the document's name with that extension, the question about replacing a file SHALL name the file that will be written, and Save SHALL keep the document's path. The last used folder SHALL be the one an accepted open or save dialog chose; a cancelled dialog SHALL leave it unchanged. File > Open Recent SHALL list at most the chosen number of files, and lowering the number SHALL shorten the list at once.

#### Scenario: Save As follows the folder setting [pane_save_as_folder]

- **WHEN** Save As is opened for a saved document with the setting on, then off
- **THEN** it starts at the document's path, then at the last used folder with the same file name

#### Scenario: Accepted dialogs set the last used folder [pane_last_used_folder]

- **WHEN** a file dialog moves to another folder and is cancelled, then does so again and is accepted
- **THEN** the last used folder stays the same, then becomes the chosen folder, where the next Save As starts

#### Scenario: The recent list honours its length [pane_recent_count]

- **WHEN** the list holds five files, the length is set to three, and then to zero
- **THEN** the three most recent remain, then none, and opening a file adds no entry

#### Scenario: Save As writes the extension in the chosen case [pane_extension_case]

- **WHEN** a document is saved with Save As as `shot.png` with Use Upper Case, and again with Use Lower Case
- **THEN** the dialog proposes and writes `shot.PNG` the first time and `shot.png` the second

### Requirement: Units and Rulers pane options

The Units & Rulers pane SHALL offer a Type unit of Pixels (the default), Points or Millimeters, and SHALL offer Print and Screen New Document Preset Resolutions (300 and 72 pixels per inch by default) in pixels per inch or per centimeter. The options bar's type size and the Character panel's size and leading SHALL show and accept values in the Type unit, converted at the document's resolution and honouring the Point/Pica Size setting, without changing stored type. A unit typed after a Character panel value SHALL override the Type unit. New document presets measured in physical units SHALL use the print resolution, and presets measured in pixels the screen resolution.

#### Scenario: Type fields use the chosen unit [pane_type_unit]

- **WHEN** a type layer in a 144 ppi document is selected and the Type unit is switched to Points, and a size is typed
- **THEN** both fields show half the pixel size in points, the stored size does not change on the switch, and the typed size is stored as twice its value in pixels

#### Scenario: Presets use the preset resolutions [pane_preset_resolutions]

- **WHEN** the print and screen resolutions are changed and New is opened
- **THEN** a paper preset opens at the print resolution and a web preset at the screen resolution

### Requirement: Guides, Grid and Slices pane options

The Guides, Grid & Slices pane SHALL offer a Smart Guides colour (Magenta by default), a slice line colour (Light Blue by default), `Show Slice Numbers` (on by default) and `Show Slice Badges` (on by default). Smart guide lines and user slices SHALL be drawn in the chosen colours, and slice numbers SHALL be drawn only while the setting is on. While Show Slice Badges is on, each slice large enough SHALL carry a badge beside its number that tells an Image slice from a No Image slice.

#### Scenario: Overlays follow the chosen appearance [pane_overlay_appearance]

- **WHEN** the smart guide and slice colours are changed and slice numbers are turned off while both overlays are visible
- **THEN** the lines are drawn in the new colours and no slice number is drawn

#### Scenario: Badges tell the slice content [pane_slice_badges]

- **WHEN** an Image slice and a No Image slice are shown, and Show Slice Badges is then turned off
- **THEN** the two badges differ, and turning the setting off removes both and leaves the numbers

#### Scenario: The document reports a No Image slice [pane_slice_content]

- **WHEN** a document has one Image slice and one No Image slice
- **THEN** only the second is reported as No Image, and an unknown slice is not
