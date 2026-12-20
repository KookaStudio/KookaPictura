# Picture Package Specification

## Purpose

Arrange repeated or individually assigned photographs into printable Pictura documents using built-in and shareable custom page layouts.

## Requirements

### Requirement: Picture Package sources and layout controls

File ▸ Automate ▸ Picture Package SHALL open without an active document. It
SHALL offer File and Folder sources, a layout preview, built-in layouts for
US Letter and A4, layout editing and native import/export, resolution, color
mode, flattening and labels. It SHALL default to 300 ppi, RGB 8-bit, editable
layers and labels off. Resolution SHALL accept whole values from 36 to 600 ppi,
and color mode SHALL offer RGB, grayscale, CMYK and Lab at 8 bits.

File mode SHALL repeat the selected image in each region of one page. It
SHALL allow the user to replace an individual region's image through a file
picker or by dropping one local file on that region. Folder mode SHALL create
one repeated-photo page per visible regular JPEG or PNG directly in that
folder, with no symlink traversal, ordered by lowercased Unicode filename and then
original filename. File mode SHALL accept JPEG and PNG.

#### Scenario: Picture Package is available without a document [pp_dialog]

- **WHEN** the user invokes Picture Package with no documents open
- **THEN** the stated controls, layouts and defaults are available

#### Scenario: File mode repeats and replaces individual photos [pp_replace]

- **WHEN** a user assigns a file and replaces one region via the chooser or file drop
- **THEN** one page contains the base file in unmodified regions and the replacement file only in the selected region

#### Scenario: Folder mode produces one package per file [pp_folder]

- **WHEN** a folder contains b.jpg, A.png, a nested photo, a hidden JPEG and a symlink
- **THEN** two package documents open, one repeating A and one repeating b, in that order

### Requirement: Native custom layouts

The editor SHALL let users set the layout name and page dimensions, preview
regions, add and remove them and edit each region's X, Y, width and height in
millimeters. Load and Save SHALL support `.kpl`, a UTF-8 text document with
optional LF or CRLF line endings and an optional final line ending. Version 1
SHALL contain these lines in order:

```text
pictura-picture-package 1
name Two 4 × 6 prints
page-mm 215.900 279.400
slot-mm 15.000 20.000 152.400 101.600
slot-mm 15.000 140.000 152.400 101.600
```

The layout name SHALL be 1–80 Unicode characters excluding controls, with
no leading or trailing whitespace. Geometry tokens SHALL use unsigned
decimal millimeters with at most three fractional digits and a period as
the decimal separator. A single ASCII space SHALL separate geometry tokens. Coordinates start at the upper-left. Layouts SHALL
contain 1–64 slots and fit within 16 KiB. Page dimensions SHALL be 25–650 mm
per side. Slots SHALL have positive area and stay inside their page, with no
overlap. Shared edges are permitted. Order SHALL be preserved. Saving SHALL
write the version 1 format and loading it SHALL reproduce name and geometry.
Invalid grammar, unknown versions and invalid geometry SHALL be reported
without replacing the last valid layout.

#### Scenario: A custom layout can be edited saved and reused [pp_layout]

- **WHEN** a user edits a built-in or custom layout, adds and removes a region, saves it and reopens it
- **THEN** the name, page size and ordered region geometry round-trip and the preview shows the same layout

#### Scenario: Invalid native layouts are refused [pp_bad_layout]

- **WHEN** the user loads a malformed, oversized, overlapping, out-of-bounds or unknown-version layout
- **THEN** the error is shown and the previously selected layout still applies

### Requirement: Printable output documents

Page size and resolution SHALL be stored on each output. Physical edges SHALL
map independently to the nearest pixel at the selected resolution, with any
zero-area result refused before generating a page. Each photo SHALL fit
proportionally and be centered in its region without cropping. Best-fit 90°
rotation SHALL be optional and off by default. When on, ties SHALL stay
unrotated. Apply valid embedded EXIF rotation and mirroring before region
fit. Convert embedded RGB and grayscale profiles to sRGB, and interpret
untagged sources as sRGB. An invalid orientation or invalid or unsupported
profile SHALL abort the job before opening output. The background SHALL be
white. Labels SHALL support None, Filename
and Custom Text and have selectable font and point size from 6 to 72 pt,
defaulting to 10 pt. Custom text SHALL accept up to 256 Unicode characters. Labels SHALL occupy
a clipped reserved strip at the bottom of their own region.

Layered output SHALL keep the background, each placed image and each
applicable text label separately editable. Flattened output SHALL be a single
layer with equivalent visible content in the selected mode. A successful job
SHALL open the completed packages as new unsaved, modified documents that
follow the usual unsaved-changes prompt when closed. Source files and existing
open documents SHALL remain unchanged.

#### Scenario: Print sizes and profiles are preserved [pp_geometry]

- **WHEN** different-aspect-ratio, profiled, EXIF-rotated and mirrored sources are placed into a known layout at a chosen resolution
- **THEN** the page has the expected size and resolution, regions and transparent source areas show white where appropriate, and rotation and conversion follow the settings

#### Scenario: Invalid source metadata prevents output [pp_bad_metadata]

- **WHEN** a source contains an invalid orientation or a malformed or unsupported color profile
- **THEN** the job identifies the input and creates no package

#### Scenario: Labels and layered output remain editable [pp_layers]

- **WHEN** packages are created layered and flattened with filename or custom text labels
- **THEN** the layered version has separate raster and type layers and the flattened version has one layer with equivalent visible content

#### Scenario: Generated packages prompt before closing [pp_unsaved]

- **WHEN** the user closes a newly generated package and cancels the unsaved-changes prompt
- **THEN** the package remains open, modified and unsaved

### Requirement: Bounded generation and publication

Before generation the job SHALL enforce at most 48 output pages, at most
256 placements in total and at most 64 million pixels per page, with checked
arithmetic. It SHALL refuse sources over 32 MiB, 16 million pixels or 8192 pixels on either side, malformed
inputs and work that fails memory admission. It SHALL hold at most one
decoded source at a time and account for retained page data throughout
preparation and every view handoff until normal document accounting begins. Progress and cancellation SHALL be available during
generation. A handled cancellation or failure SHALL create no document tab.

#### Scenario: Resource limits refuse unsafe jobs [pp_limits]

- **WHEN** a page, input or job is oversized, arithmetic overflows or memory admission is refused
- **THEN** the app reports the reason, performs no refused work and opens no partial output

#### Scenario: Incomplete jobs open no documents [pp_cancel]

- **WHEN** cancellation or source failure occurs after a page is prepared, or installing a later staged view fails
- **THEN** all prepared pages are discarded and the existing tabs and source files remain unchanged

#### Scenario: Physical output can be printed at actual size [pp_print]

- **WHEN** a package with known geometry is printed at actual size with scaling disabled
- **THEN** the physical page and printed regions correspond to the chosen layout within print-device tolerance
