# document/raw-file-workflow Specification

## Purpose
Define how Pictura Raw opens and develops source files, manages settings and filmstrip selections, and produces native documents and exports.

## Requirements

### Requirement: Source commands

The file dialog SHALL offer Open Image, Done and Cancel. Shift SHALL invert the persisted Open Object preference. Alt SHALL offer Open Copy and skip all implicit source writes. Filter, processor and embedded editing SHALL keep their existing acceptance paths.

#### Scenario: Open a copy
- **WHEN** users hold Alt and accept edits to a DNG and a sidecar-backed source
- **THEN** the developed documents open and the file, sidecar and database remain unchanged

#### Scenario: Choose a primary action
- **WHEN** users toggle Open Object, reopen the dialog and press Shift, then exercise Done and Cancel separately
- **THEN** the label and action agree, Done saves without opening and Cancel discards pending changes

#### Scenario: Restrict Open Object
- **WHEN** users choose Open Object with a rendered source, custom output profile, resize, output sharpening or enhancement
- **THEN** the dialog SHALL explain the restriction before saving any edits and show the 8-bit depth for compatible objects

### Requirement: Workflow output

The workflow link SHALL expose supported RGB output profiles, 8 or 16 bits per channel, size, print resolution and sharpening for screen, matte or glossy paper with selectable strength. Rendered output SHALL use the workflow after development.

#### Scenario: Control print resolution
- **WHEN** users change only ppi and inspect the resulting document
- **THEN** the print resolution changes and the pixel dimensions and samples stay unchanged

#### Scenario: Convert native samples
- **WHEN** users choose a second RGB profile, change depth and resize a color chart
- **THEN** native samples, profile metadata, precision and dimensions match the requested conversion

#### Scenario: Sharpen for output
- **WHEN** users render the same edge with sharpening disabled and with different target and amount selections
- **THEN** output contrast responds to target and amount and Detail settings stay unchanged

### Requirement: Save Image

Save Image SHALL retain the existing raw DNG controls and add JPEG, TIFF and PSD rendered exports with destination, base name and sequence number. It SHALL protect every source, ask before replacement, report failures and allow cancellation without closing Raw.

#### Scenario: Export rendered formats
- **WHEN** users save an adjusted fixture to JPEG, TIFF and PSD, reopen each and inspect DNG compatibility controls
- **THEN** all rendered files contain the edits at the chosen dimensions and lossy DNG remains gated by compatibility

#### Scenario: Protect batch destinations
- **WHEN** users number a selection from 7, target a source path, decline replacement of another file and cancel during export
- **THEN** numbering follows selection order, protected files are unchanged and unfinished writes leave no partial output

### Requirement: Settings and defaults

The settings menu SHALL expose image settings, previous conversion, defaults, custom state and preset commands. Stored file settings SHALL take priority over matching camera defaults, followed by master defaults. Model, serial and ISO SHALL be available to refine defaults.

#### Scenario: Recall settings
- **WHEN** users switch between initial edits, previous conversion, defaults and a preset then change a control
- **THEN** the controls and preview follow each choice and identify the final state as custom

#### Scenario: Resolve defaults
- **WHEN** users open files with and without saved edits under different model, serial and ISO overrides
- **THEN** saved edits win and unedited files use the most specific applicable override or the master default

### Requirement: Library

Users SHALL create, name, organize, selectively apply and confirm replacement of presets, including native files and the XMP settings subset supported by the codec. Snapshots SHALL support rename, update, restore and delete with per-file persistence on normal save.

#### Scenario: Select preset groups
- **WHEN** users save selected groups, reload both formats and decline an overwrite
- **THEN** selected groups apply, unselected values stay intact and the earlier preset is preserved

#### Scenario: Manage snapshots
- **WHEN** users create, rename and update snapshots, use Done, reopen, restore and delete, then open a second source
- **THEN** the named edits survive reopening and stay isolated by source

### Requirement: Filmstrip

The filmstrip SHALL allow review, multiple selection, selective synchronization and batch output without retaining full decoded buffers for every source. It SHALL offer compatible selections to existing HDR and panorama operations.

#### Scenario: Review and synchronize
- **WHEN** users edit three sources independently, synchronize one group to a subset and revisit each source
- **THEN** only selected values change, each source retains its own baseline and decoded storage remains bounded

#### Scenario: Merge selections
- **WHEN** users send compatible selections to HDR and panorama and cancel each operation
- **THEN** the merge receives selected sources and cancellation preserves the session

### Requirement: Rendered sources

Users SHALL be able to explicitly develop JPEG and TIFF files and opt into automatic development for files with saved edits. Ordinary opens SHALL remain unchanged by default.

#### Scenario: Develop a rendered file
- **WHEN** users open JPEG and TIFF fixtures explicitly, save edits, then reopen with automatic handling disabled and enabled
- **THEN** explicit development uses the source, default opens remain ordinary and automatic handling restores edits without rewriting pixels

### Requirement: Mode and output variants
Filter SHALL omit file-only snapshots. Raw open SHALL support a user-supplied compatible RGB profile and a clearly labelled local approximation for Enhance Details.

#### Scenario: Use a user profile and local detail enhancement
- **WHEN** a user selects a compatible RGB profile and turns on Enhance Details
- **THEN** the workflow carries both choices into development and the UI identifies the approximation

#### Scenario: Restrict snapshots
- **WHEN** a user compares Filter with Raw open
- **THEN** only Raw open offers snapshots

#### Scenario: Group exposures for an HDR panorama
- **WHEN** users select consecutive exposure brackets for an HDR panorama
- **THEN** the dialog explains the 8-bit merge limit, asks for a bracket size, refuses incomplete groups and sends one merged rendering per group to Photomerge
