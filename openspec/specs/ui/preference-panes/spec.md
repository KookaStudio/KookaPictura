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

### Requirement: Auto-Update Open Documents

The General pane SHALL offer `Auto-Update Open Documents` (off by default). While it is on, a document whose file is changed by another program SHALL be reloaded as one undoable Revert state, once the file has stopped changing and the document is idle. A file changed while Pictura was still reading it SHALL count as changed. The status bar SHALL say that a document is being updated before it is read, and that it was updated afterwards. A document with unsaved changes SHALL NOT be reloaded, and the status bar SHALL say so. Saving a document from Pictura SHALL NOT reload it. A file that cannot be read SHALL leave the document as it was.

#### Scenario: A clean document follows its file [pane_auto_update]

- **WHEN** the file of an unmodified document is rewritten with the setting off, then on, and the update is undone
- **THEN** the document changes only the second time, stays unmodified, and Undo brings back the earlier pixels

#### Scenario: Unsaved changes are kept [pane_auto_update_dirty]

- **WHEN** the file of a document with unsaved changes is rewritten while the setting is on
- **THEN** the document and its history do not change, and the status bar says so

#### Scenario: A file changes while it opens [pane_auto_update_opening]

- **WHEN** a file is rewritten after Pictura decoded it and before its document is shown, with the setting on
- **THEN** the document is reloaded with the new pixels

#### Scenario: Saving does not reload [pane_auto_update_own_save]

- **WHEN** a document is saved from Pictura while the setting is on
- **THEN** no Revert state is added

### Requirement: Placement options

The General pane SHALL offer `Resize Image During Place` (on by default) and `Place Or Drag Raster Images As Smart Objects` (on by default). Both SHALL apply to File > Place and to files dropped on the canvas. While the first is on, a file larger than the canvas SHALL be scaled to fit it; while it is off, the file SHALL be placed at its own size. The placed layer SHALL be centred on the canvas, whatever its size. While the second is off, a raster file SHALL become a normal pixel layer; PSD, PSB, PDF and AI files SHALL stay smart objects. Each placement SHALL remain one history state.

#### Scenario: Place keeps the full size [pane_place_resize]

- **WHEN** a file larger than the canvas is placed with Resize Image During Place on, then off
- **THEN** the first layer fits the canvas and the second has the size of the file and is centred

#### Scenario: A smaller file is centred [pane_place_centred]

- **WHEN** a file smaller than the canvas is placed with Resize Image During Place on, then off
- **THEN** both layers have the size of the file and are centred on the canvas

#### Scenario: Raster files become normal layers [pane_place_raster]

- **WHEN** a PNG file and a PSD file are placed with Place Or Drag Raster Images As Smart Objects off
- **THEN** the PNG is a normal pixel layer with the pixels of the file, the PSD is a smart object, and each placement is one history state

### Requirement: Pixel-grid snapping

The General pane SHALL offer `Snap Vector Tools And Transforms To Pixel Grid` (on by default). While it is on, a new pen anchor, a drawn shape's corners, a dragged anchor and a dragged transform handle SHALL land on whole pixels, and a dragged path, several dragged anchors and a moved transform box SHALL move by whole pixels. A View > Snap To target in reach SHALL win over the pixel grid. A 90° rotation, whether from a command, the angle field, the rotate handle or Transform Again, SHALL NOT leave an axis-aligned box between pixels, and Transform Again SHALL NOT repeat the move that put the earlier box on the grid. The arrow keys SHALL move the path components or anchors selected with the Path Selection and Direct Selection tools by one pixel, or ten with Shift; while the setting is off, that distance SHALL be divided by the zoom factor.

#### Scenario: Pen and shapes land on pixels [pane_snap_vector]

- **WHEN** a pen anchor is placed and a rectangle is drawn between pixels, with the setting on, then off
- **THEN** the coordinates are whole pixels the first time and fractional the second

#### Scenario: A snapped pen path closes [pane_snap_pen_close]

- **WHEN** the start of a pen path snapped to a whole pixel and, zoomed in, the user clicks again where they first clicked
- **THEN** the path closes instead of gaining another anchor

#### Scenario: Path drags and nudges [pane_snap_path]

- **WHEN** a path component is dragged and nudged at 200% zoom with the setting on, then off
- **THEN** it moves by whole pixels the first time, and a nudge moves it half a pixel the second

#### Scenario: Transforms land on pixels [pane_snap_transform]

- **WHEN** a layer of even width and odd height is rotated by 90° with the command, the angle field and the rotate handle, and a transform handle is dragged to a point between pixels, with the setting on
- **THEN** the corners of the transform box are on whole pixels

#### Scenario: A repeated turn lands on pixels [pane_snap_repeat]

- **WHEN** a 20 × 11 layer is rotated by 90° with the setting on, and Transform Again is applied to a 20 × 10 layer
- **THEN** both land on whole pixels and the second turns about its own centre

#### Scenario: Snap targets win [pane_snap_priority]

- **WHEN** a point near a guide that lies between pixels is snapped with the pixel grid on
- **THEN** it lands on the guide on that axis and on a whole pixel on the other

#### Scenario: A shape stays on a guide [pane_snap_shape_guide]

- **WHEN** a rectangle is dragged from a guide that lies between pixels, with Align Edges off and the pixel grid or the rectangle's own Snap To Pixels on
- **THEN** its edge stays on the guide and its other edges are on whole pixels

### Requirement: Image Previews

The File Handling pane SHALL offer `Image Previews` with Never Save, Always Save and Ask When Saving (the default). A preview SHALL be a JPEG thumbnail of the saved image, at most 160 pixels on its long side, stored in PSD and PSB files. Always Save SHALL write a current one on every save and Never Save SHALL write none, removing one the file had. With Ask When Saving, Save As and Save a Copy SHALL offer a Thumbnail option, and Save SHALL repeat the last answer for that document, or refresh a thumbnail only if the file had one.

#### Scenario: Always and Never [pane_image_previews]

- **WHEN** a document is saved as PSD with Always Save, then with Never Save
- **THEN** the first file carries a thumbnail and the second carries none

#### Scenario: Ask When Saving [pane_image_previews_ask]

- **WHEN** a document is saved with Save As and Ask When Saving, with the Thumbnail option cleared, then set, and then saved again
- **THEN** the first file has no thumbnail and the other two have one

#### Scenario: The thumbnail shows the saved image [pane_image_previews_current]

- **WHEN** a document with an old thumbnail is edited and saved
- **THEN** the thumbnail decodes to the new image, keeps its aspect ratio and is at most 160 pixels long

#### Scenario: An invalid choice is repaired [pane_image_previews_repair]

- **WHEN** the preferences file holds an unknown Image Previews value
- **THEN** it reads back as Ask When Saving
