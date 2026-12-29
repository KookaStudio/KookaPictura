# ui/brush-preset-picker

## MODIFIED Requirements

### Requirement: Brush preset picker cog menu and New Brush dialog

The Brush Preset picker SHALL show a cog button in its header that opens a
CS6-style menu containing New Brush Preset…, New Brush Group…, Rename Brush…,
Delete Brush…, the checkable display toggles Brush Name, Brush Stroke, Brush
Tip, Show Additional Preset Info, Show Search Bar, and Show Recent Brushes,
Append Default Brushes…, Import Brushes…, Export Selected Brushes…, Get More
Brushes…, Converted Legacy Tool Presets, and Legacy Brushes. Unsupported
external entries SHALL be disabled. New Brush Preset, Rename Brush, Delete
Brush, Append Default Brushes, and Brushes library import/export SHALL act on
the Brushes preset library, and display toggles SHALL refresh the grid.

The header SHALL also show a `+` button that opens the New Brush dialog with a
preview of the current tip, a Name field defaulting to `Soft Round <size> 1`,
the checkboxes Capture Brush Size in Preset, Include Tool Settings, and Include
Color, and OK/Cancel buttons. Accepting SHALL append a new Brushes preset with
its thumbnail, show it in the picker grid, make it selectable, and let it
paint; cancelling SHALL leave the library unchanged.

#### Scenario: The cog menu and New Brush dialog create a preset

- **WHEN** the `+` button or New Brush Preset… is used to name and accept a new preset
- **THEN** the Brushes library, picker grid, and controller gain that preset, its thumbnail is visible, and painting with it changes the document

#### Scenario: Rename, delete, and search update the grid

- **WHEN** a saved preset is renamed, deleted, or filtered through the shown Search Brushes field
- **THEN** the Brushes library and picker grid reflect the change immediately

#### Scenario: Unsupported library entries are not enabled no-ops

- **WHEN** the cog menu is opened
- **THEN** entries the app does not support (Get More Brushes…, Converted Legacy Tool Presets, Legacy Brushes) are present and disabled

### Requirement: Brush sections and search

The Brush Preset picker SHALL list brushes under section headers. Built-in
brushes SHALL be grouped as General, Dry Media, Wet Media, and Special Effects
Brushes. Brushes imported from a `.abr` file SHALL be grouped under its file name,
and that name SHALL survive saving the library. Other brushes SHALL be under My
Brushes. A group the user chose SHALL take the place of these sections. Clicking a header SHALL collapse or expand its section.

The Search Brushes field SHALL be visible by default whenever the grid is. It
SHALL keep the brushes whose own name or section name contains the text, ignoring
case, including those in collapsed sections. Show Search Bar SHALL hide it.

#### Scenario: Built-in brushes are listed in families [bpp_sections]

- **WHEN** the picker opens with the default library
- **THEN** every brush is under one of the four families and each header takes a full row

#### Scenario: An imported file is a section [bpp_section_import]

- **WHEN** a `.abr` file is imported and the library is saved and read back
- **THEN** its brushes are listed under the file name both times

#### Scenario: A header collapses its section [bpp_section_collapse]

- **WHEN** a header is clicked, a brush in it is searched for, and the header is clicked again
- **THEN** the brushes hide, the search still finds the brush, and all of them return without changing the current brush

#### Scenario: Search is ready when the picker opens [bpp_search_default]

- **WHEN** the picker opens and part of a brush or section name is typed
- **THEN** the search field is already visible and only matching brushes and their headers remain

## ADDED Requirements

### Requirement: Brush groups

The user SHALL be able to edit the picker's sections as groups. New Brush Group…
SHALL ask for a name and move the selected brushes into the new group. Ctrl or
Shift with a click SHALL extend the selection without changing the current brush.
A header's context menu SHALL offer Rename Group…, Move Group Up, and Move Group
Down. A brush's context menu SHALL offer Move to Group with every group and
default section. Dragging the selected brushes onto a section SHALL move them
there, and dragging a header onto a section SHALL give the group that place.

Moved brushes SHALL be listed last in their group. A name another group has,
ignoring case, SHALL be refused. A group without brushes SHALL NOT be listed.
Groups, their order, and their brushes SHALL survive saving the library, and a
group edit SHALL keep the current brush. The picker SHALL stay open while its
menus and dialogs are used.

#### Scenario: A group is created from the selection [bpg_create]

- **WHEN** two brushes are selected and New Brush Group… is given a name
- **THEN** a last section with that name holds both, also after a save, and the current brush is the same

#### Scenario: A group is renamed [bpg_rename]

- **WHEN** a collapsed group is renamed
- **THEN** it keeps its place, its brushes, and its collapsed state under the new name

#### Scenario: A taken name is refused [bpg_taken]

- **WHEN** a group is given another group's name in different case
- **THEN** a warning is shown and the groups do not change

#### Scenario: A brush moves to another group [bpg_move_brush]

- **WHEN** a brush is moved to another group and back
- **THEN** it is last in each group in turn, and the group order does not change

#### Scenario: A group moves [bpg_move_group]

- **WHEN** the first group is moved down
- **THEN** it is second, also after a save, and it cannot have been moved up before

#### Scenario: Dragging moves brushes and groups [bpg_drag]

- **WHEN** two brushes are dropped on a section and a header is dropped on another section
- **THEN** the brushes are in that section and the group is at the other's place

#### Scenario: Appended defaults keep the order [bpg_append]

- **WHEN** a group is moved and the default brushes are appended
- **THEN** the group order does not change
