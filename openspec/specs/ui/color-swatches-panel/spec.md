# color-swatches-panel Specification

## Purpose
Foreground and background colour state, the Color panel controls, and the Color and Swatches dock.

## Requirements

### Requirement: Foreground and background colour state
The system SHALL hold a foreground and a background colour for the application.
The Eyedropper tool SHALL set the foreground colour, and the Color and Swatches
panels SHALL read and write the same state.

#### Scenario: Eyedropper sets the foreground
- **WHEN** the Eyedropper samples a pixel
- **THEN** the foreground colour becomes the sampled colour

#### Scenario: Panel edit updates the state
- **WHEN** the user changes the colour in the Color panel
- **THEN** the foreground colour changes and any bound display updates

### Requirement: Color panel controls
The system SHALL provide RGB and HSB sliders, a hexadecimal field, and a colour
spectrum, and SHALL keep them synchronised with the foreground colour. Each
colour slider SHALL use a tracking slider so pressing on the groove and dragging
changes the channel continuously, rather than page-stepping or jumping to the
clicked position and stopping there.

#### Scenario: Slider and hex stay in sync
- **WHEN** the user changes any colour control
- **THEN** the other controls and the foreground swatch reflect the same colour

#### Scenario: Dragging a colour slider tracks continuously [lcs_slider_track]
- **WHEN** the user presses a Color panel slider's groove and drags without
  releasing
- **THEN** that channel follows the pointer continuously for the whole drag and
  the other controls update live

### Requirement: Default swatch grid
The system SHALL provide a Swatches panel with a default swatch grid; clicking a
swatch SHALL set the foreground colour.

#### Scenario: Click a swatch
- **WHEN** the user clicks a swatch
- **THEN** the foreground colour becomes that swatch colour

### Requirement: Color and Swatches dock and toggle
The system SHALL host the Color and Swatches panels in registered docks with
stable `objectName`s and SHALL expose `Window > Panels > Color` and
`Window > Panels > Swatches` toggles.

#### Scenario: Toggle the Color panel
- **WHEN** the user toggles Color from the Window menu
- **THEN** the panel is shown or hidden

### Requirement: Reflowing swatch grid

The Swatches panel SHALL present its swatches in a grid whose column count
follows the width it is given, so the panel shows more swatches per row as it is
made wider and its height follows from the resulting row count. A point SHALL
map to the swatch whose cell contains it, and to no swatch in a gap or past the
end.

#### Scenario: Width decides the columns [sw_reflow_columns]

- **WHEN** the grid is given a width that fits five swatch cells
- **THEN** its column count is five and its height is the rows that implies

#### Scenario: A point maps to a swatch [sw_reflow_index_at]

- **WHEN** a point inside the first swatch's cell is tested
- **THEN** `indexAt` returns the first swatch's index

#### Scenario: A point past the end maps to nothing [sw_reflow_past_end]

- **WHEN** a point below the last row of swatches is tested
- **THEN** `indexAt` returns -1

### Requirement: Swatch click modifiers

A plain click on a swatch SHALL set the foreground colour, a ctrl-click SHALL set
the background colour, and an alt-click SHALL remove the swatch. Each named
swatch SHALL show its name as a tooltip.

#### Scenario: Plain click sets the foreground [sw_click_foreground]

- **WHEN** a swatch is clicked without a modifier
- **THEN** the foreground colour becomes that swatch's colour

#### Scenario: Ctrl-click sets the background [sw_click_background]

- **WHEN** a swatch is ctrl-clicked
- **THEN** the background colour becomes that swatch's colour

#### Scenario: Alt-click deletes [sw_click_alt_delete]

- **WHEN** a swatch is alt-clicked
- **THEN** the swatch is removed from the grid

### Requirement: Swatch footer and context menu

The panel SHALL provide New and Delete actions in a footer and SHALL provide
Reset in the context menu. New SHALL add a swatch from the current foreground
colour, Delete SHALL remove the marked swatch, and Reset SHALL restore the
default palette. Clicking the empty space past the last swatch SHALL also
request a new swatch.

#### Scenario: New adds a foreground swatch [sw_footer_new]

- **WHEN** the New action is invoked with a foreground colour set
- **THEN** a swatch of that colour is appended to the grid

#### Scenario: Reset restores the palette [sw_footer_reset]

- **WHEN** the Reset action is invoked after swatches were added or removed
- **THEN** the grid holds the default palette again

### Requirement: Existing default palette preserved

The Swatches panel SHALL make the colors of the earlier fixed grid available
through its Legacy Swatches command. A fresh application profile SHALL present
the grouped default palette.

#### Scenario: Default palette matches [sw_default_palette]

- **WHEN** a user appends Legacy Swatches to a fresh profile
- **THEN** the library contains a Legacy Swatches group with the forty-eight colors of the earlier palette

### Requirement: Swatches added from the picker

The Swatches panel SHALL accept a colour and name added from the color picker
and append them to the grid. The panel SHALL generate `Swatch N` names for
swatches added through its New action, where N is one more than the highest
existing `Swatch N` name.

#### Scenario: The picker adds a swatch [sw_add_from_picker]

- **WHEN** the color picker adds a colour to the panel
- **THEN** the grid contains that colour under the entered name

#### Scenario: New uses a generated name [sw_generated_name]

- **WHEN** New is invoked twice on a fresh panel
- **THEN** the added swatches are named `Swatch 1` and `Swatch 2`

### Requirement: Swatches persist across sessions

The Swatches panel's contents SHALL persist in the authoritative native current
list and SHALL be restored on the next launch. When both that list and legacy
swatch data are absent the default palette SHALL open; a stored empty panel
SHALL stay empty. Legacy session data SHALL migrate without loss. Saving an
unrelated setting SHALL preserve the stored swatches.

#### Scenario: Added swatches survive a restart [sw_persist_restart]

- **WHEN** a swatch is added and a new window is created
- **THEN** the panel contains the added swatch

#### Scenario: An empty panel survives a restart [sw_persist_empty]

- **WHEN** every swatch is removed and a new window is created
- **THEN** the panel is empty and the default palette is not restored

#### Scenario: An older store opens the default palette [sw_persist_default]

- **WHEN** neither the current list nor the legacy session store has swatch data
- **THEN** the panel holds the default palette

#### Scenario: An unrelated save keeps the swatches [sw_persist_unrelated_save]

- **WHEN** another setting is saved without touching the panel
- **THEN** the stored swatches are unchanged

### Requirement: Color panel swatches open the picker

A single click on the Color panel's foreground or background swatch SHALL make
that swatch active without opening a dialog. A double-click on either swatch
SHALL make it active and open the Color Picker with its current colour.
Accepting the picker SHALL set the active swatch to the chosen colour;
cancelling SHALL leave the colour unchanged.

#### Scenario: Color panel swatch click selects the active swatch [cp_swatch_click_selects]

- **WHEN** the user single-clicks the Color panel's background swatch
- **THEN** the background becomes the active swatch and no Color Picker opens

#### Scenario: Color panel swatch opens the picker

- **WHEN** the user double-clicks the Color panel's foreground swatch and accepts a new colour in the picker
- **THEN** the picker was opened for the foreground and the shared foreground colour becomes the accepted colour

### Requirement: Swatches panel display modes

The Swatches panel SHALL offer Text Only, Small Thumbnail, Large Thumbnail, Small List, and Large List. Small Thumbnail SHALL remain the default. Thumbnail modes SHALL reflow, list modes SHALL use one row per swatch with a color sample and name, and Text Only SHALL show the names without color samples. The active mode SHALL remain checked and survive an application restart. Switching modes SHALL preserve the swatch order and active swatch. Every mode SHALL keep the existing pick and delete modifiers.

#### Scenario: Swatch display modes preserve the active item [sw_mode_layout]
- **WHEN** a user marks a swatch and switches between every panel display mode
- **THEN** the thumbnail grid, named lists and names-only rows render in the chosen arrangement and the same swatch stays marked and actionable

#### Scenario: Swatch display mode persists [sw_mode_persists]
- **WHEN** a user selects Large List and loads a fresh Swatches panel from the same profile
- **THEN** Large List is active and checked and the swatch order stays the same

### Requirement: Rename a swatch from the panel

A plain double-click on a swatch, or choosing Rename Swatch from its context menu, SHALL open a name dialog for the clicked swatch. Acceptance with a nonblank name SHALL update the shared current swatch list and its tooltip. The update SHALL preserve the live store ID, position, color, and native color data. The accepted name and native color data SHALL survive reopening the durable store. Cancelling or accepting the same name SHALL leave the list unchanged.

#### Scenario: Rename updates the shared named swatch [sw_panel_rename]
- **WHEN** the user renames a swatch and reopens the current list
- **THEN** the new name is visible while the swatch ID, color, order, and any imported native color data are preserved

#### Scenario: Cancelling rename preserves the original [sw_panel_rename_cancel]
- **WHEN** the user closes the name dialog without accepting
- **THEN** the original name and color remain unchanged

### Requirement: Swatch library commands from the panel

The panel SHALL load both ACO and ASE using the shared preset codec. Load SHALL append, and Replace SHALL stage a readable library before asking whether to Save, Discard, or Cancel the current set. Save SHALL replace only after a successful complete save of the prior list. Discard SHALL publish only the loaded rows, and cancellation or save failure SHALL leave the current list unchanged. Save Swatches SHALL export the current set as ACO and Save Swatches For Exchange SHALL export it as ASE. Named supported files in the standard library folder SHALL offer Append and Replace through the panel, and Reset Swatches SHALL offer replace, append or cancel without a file-save prompt.

#### Scenario: ACO Load appends and ASE Replace can be cancelled [sw_library_append_replace]
- **WHEN** the user loads an ACO file and chooses an ASE file to replace it, first cancelling and then choosing Discard
- **THEN** Load preserves the earlier rows and appends the ACO swatches, Cancel preserves them, and Discard publishes only the ASE swatches

#### Scenario: Replace saves the prior set before publishing [sw_library_save_before_replace]
- **WHEN** the user chooses Save before replacing a library
- **THEN** the ACO file contains the entire previous set and the replacement becomes active only if the save completes

#### Scenario: A stale or failed replacement leaves current swatches intact [sw_library_stale_and_failed]
- **WHEN** another shared-store edit invalidates a pending replacement, or saving the prior set fails
- **THEN** the replacement cannot overwrite the current list

#### Scenario: The two save commands select their native formats [sw_library_save_formats]
- **WHEN** Save Swatches and Save Swatches For Exchange are each accepted with a filename
- **THEN** a readable ACO and ASE respectively contain the shared swatch names and colors

#### Scenario: Named libraries and reset are panel actions [sw_library_named_reset]
- **WHEN** a supported library exists in the standard folder and a user opens the panel menu
- **THEN** its named Append and Replace entries are offered, and Reset offers Replace, Append, and Cancel without losing the list on cancellation

### Requirement: Grouped Swatches library
The Swatches panel SHALL organize colors into collapsible built-in and user-created groups while keeping old flat libraries readable.

#### Scenario: Organize a saved collection
- **WHEN** a user opens a built-in group or creates and edits a user group
- **THEN** its colors are visible when expanded, and the saved hierarchy and colors survive reopening

#### Scenario: Open a flat collection
- **WHEN** a previously saved flat swatch set opens
- **THEN** its original colors and order remain available at the root

### Requirement: Swatches panel discovery and selection
The panel SHALL support name search, separate recent colors, and selection independent of the current foreground color.

#### Scenario: Filter and display colors
- **WHEN** the user searches for a color or group and changes display options
- **THEN** matching colors and their group path remain visible, and the user can independently hide search and recents

#### Scenario: Move a selection
- **WHEN** the user drags selected swatches or a group to a destination in the panel
- **THEN** the library saves their new order and membership without creating duplicate colors

### Requirement: Swatches library commands
The panel SHALL allow appending default and legacy palettes and exporting a selection while retaining the color records supported by each file format.

#### Scenario: Export a chosen library subset
- **WHEN** a selection of groups or swatches is saved
- **THEN** only the selected colors are exported, with group structure retained in ASE

#### Scenario: Validate group blocks during interchange
- **WHEN** an ASE file contains valid nested group blocks or malformed group boundaries
- **THEN** valid groups round-trip and malformed group boundaries are rejected

### Requirement: Create a named swatch preset
The Swatches panel SHALL prompt for a name when the user chooses the footer, menu, or context-menu New Swatch Preset command. Alt-click on the footer command SHALL save using a generated name without prompting.

#### Scenario: Name a new swatch preset [sw_cc_new_name]
- **WHEN** the user names a new swatch preset and accepts the prompt
- **THEN** the panel saves the foreground color under that name in the selected group or library root

#### Scenario: Bypass the new swatch name prompt [sw_cc_new_alt]
- **WHEN** the user Alt-clicks the New Swatch footer button
- **THEN** the foreground color is saved under a generated name without opening the prompt

### Requirement: Apply a swatch to the active document
An ordinary swatch click SHALL set the foreground color and recolor selected document content that exposes an editable solid color.

#### Scenario: Apply a swatch to selected layer content [sw_cc_apply]
- **WHEN** a color is clicked while a solid-color layer is selected
- **THEN** the panel updates both the foreground color and the selected layer's color

#### Scenario: Drop a swatch onto a bitmap layer [sw_cc_layer_drop]
- **WHEN** a color is dropped onto a bitmap layer in the Layers panel or onto its visible pixels in the canvas
- **THEN** a solid color fill layer clips to that bitmap layer

### Requirement: Swatches footer icon assets

The Swatches footer SHALL use the same icon catalogue assets as the Layers footer for New Group, New, and Delete.

#### Scenario: Swatches uses the shared footer icons [sw_footer_shared_icons]

- **WHEN** the Swatches footer is constructed
- **THEN** its three creation and deletion buttons use those catalogue icons with the corresponding actions

### Requirement: Swatches item context actions

The Swatches item context menus SHALL list Append Default Swatches, Import Swatches, Export Selected Swatches, and Export Swatches for Exchange first, followed by the applicable Rename and Delete commands, a separator, New Swatch Preset, and New Swatch Group. Rename SHALL address the item under the pointer. Export and delete SHALL address the current selection after selecting the clicked item when necessary.

#### Scenario: Group and swatch menus use the clicked target [sw_context_clicked_item]

- **WHEN** a user opens an item context menu on a group or a swatch outside the current selection
- **THEN** that item becomes selected and its menu shows the library, item, and creation actions in order

#### Scenario: Context actions preserve the selection [sw_context_selection]

- **WHEN** a user opens an item context menu on one of several selected swatches and deletes the selection
- **THEN** the menu preserves the selection and deletion removes each selected item

### Requirement: Swatch application honors content locks

Swatch application SHALL update editable Type and Shape color metadata when the layer has its intrinsic pixel lock. It SHALL preserve a fully locked layer's color.

#### Scenario: Swatch colors remain editable with intrinsic pixel locks [sw_cc_intrinsic_locks]
- **WHEN** a color is clicked while live Type or Shape with its intrinsic pixel lock is selected
- **THEN** the selected layer's color changes

#### Scenario: Swatches respect Lock All [sw_cc_lock_all]
- **WHEN** a color is clicked while live Type with Lock All is selected
- **THEN** the foreground changes and the locked layer's color remains unchanged

### Requirement: Color panel RGB and hex fields

The Color panel SHALL show the active foreground or background colour as an
editable hexadecimal field and editable R, G, and B channel fields below the
colour field and ramp. Editing any field SHALL update the active colour, and
the fields SHALL follow the active swatch and any other colour change.

#### Scenario: RGB fields edit the active swatch [cp_rgb_fields_edit_active]

- **WHEN** the user changes the R, G, or B field in the Color panel
- **THEN** the active foreground or background colour becomes that RGB value, the other fields update, and the inactive colour is unchanged

#### Scenario: Hex field edits the active swatch [cp_hex_field_edits_active]

- **WHEN** the user enters a six-digit hex value with or without a `#`/`0x` prefix, or commits a three-digit shorthand, in the Color panel hex field
- **THEN** the active colour becomes that value and the RGB and hex fields show the canonical uppercase digits, while invalid or incomplete input restores the current colour

#### Scenario: Fields follow active swatch and external colour changes [cp_fields_follow_state]

- **WHEN** the active swatch changes or the foreground or background colour is changed from another control
- **THEN** the hex and RGB fields show the active colour
