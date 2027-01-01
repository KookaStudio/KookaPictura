# interop/open-as Specification

## Purpose
`File ▸ Open As…`: open a file with a decoder the user picks from a format
list instead of the one its signature or extension selects, reporting a format
mismatch when that decoder rejects the file.

## Requirements

### Requirement: Open As picks the decoder

`File > Open As…` (`Ctrl+Alt+Shift+O`) SHALL show the open file dialog with
one filter per readable format: Photoshop, Large Document Format, Generic PDF,
Generic EPS, PNG, JPEG, TIFF, WebP, GIF, BMP, and PICT. The chosen filter SHALL
select the decoder regardless of the file's extension or signature. When that
decoder rejects the file, the window SHALL report `Could not open <file>:
format mismatch or damaged file.` and open nothing. `File > Open`'s filters
SHALL list Generic PDF (`*.PDF *.PDP *.AI`) and Generic EPS (`*.EPS *.EPSF
*.PS`), and All Formats SHALL include them.

#### Scenario: Open As is a live command [open_as_command]

- **WHEN** the File menu is shown
- **THEN** `Open As…` is enabled with shortcut `Ctrl+Alt+Shift+O`

#### Scenario: The chosen format overrides the extension [open_as_forces_format]

- **WHEN** a PNG file named `photo.dat` is opened with Open As and the PNG format
- **THEN** a document opens with the PNG's pixels

#### Scenario: A PICT file opens with the PICT format [open-as-pict]

- **WHEN** a PICT file is opened with Open As and the PICT format
- **THEN** a document opens with the PICT's pixels, and a non-PICT file chosen with the PICT format reports `format mismatch or damaged file.`

#### Scenario: A mismatched format is reported [open_as_mismatch]

- **WHEN** a PNG file is opened with Open As and the Generic PDF format
- **THEN** the status reads `Could not open <file>: format mismatch or damaged file.` and no document is added

#### Scenario: Open lists PDF and EPS [open_filters_pdf_eps]

- **WHEN** the Open dialog's filters are read
- **THEN** they include `Generic PDF (*.PDF *.PDP *.AI)` and `Generic EPS (*.EPS *.EPSF *.PS)`, and All Formats includes those patterns

### Requirement: Open As and Open list SVG

`File > Open As…` SHALL list `SVG (*.SVG)` and open the chosen file with the SVG importer whatever its suffix. A file that is not SVG SHALL report the format mismatch. `File > Open` SHALL list `SVG (*.SVG)`, and All Formats SHALL include `*.SVG`.

#### Scenario: Open As forces the SVG importer [open_as_svg]

- **WHEN** an SVG named `drawing.dat` and a PNG are each opened with Open As and the SVG format
- **THEN** the first opens as layers and the second reports `format mismatch or damaged file.`

### Requirement: Open As lists files of any extension

Every format filter in the `File > Open As…` dialog SHALL match files of any extension, including files without one. Each filter SHALL keep the format's usual extensions in its name and add the `*` pattern, as in `OpenEXR (*.EXR *)`.

#### Scenario: Every format lists a misnamed file [open_as_lists_any_extension]

- **WHEN** the Open As dialog shows a folder with `renamed.dat` and a file without an extension, and each format is chosen in turn
- **THEN** both files are listed for every format

#### Scenario: A misnamed file opens through the dialog [open_as_dialog_misnamed]

- **WHEN** an OpenEXR file named `renamed.dat` is picked in the Open As dialog with the OpenEXR format
- **THEN** it opens as an OpenEXR document

#### Scenario: A file of another format is refused [open_as_dialog_mismatch]

- **WHEN** a PNG file named `picture.dat` is picked in the Open As dialog with the OpenEXR format
- **THEN** the status reads `Could not open picture.dat: format mismatch or damaged file.` and no document is added

### Requirement: Open As refuses camera raw files

Open As offers no camera raw format. A camera raw file chosen with any offered format, including TIFF, whose signature many raw files share, SHALL be refused with the format mismatch message and SHALL NOT open its embedded preview. A TIFF without a sensor image SHALL NOT be refused because its metadata names a camera maker.

#### Scenario: A raw file is not opened as TIFF [open_as_refuses_raw]

- **WHEN** a DNG with an RGB preview, named `shot.dng`, and a copy named `shot.tif` are each opened with Open As and the TIFF format
- **THEN** each reports `format mismatch or damaged file.` and no document is added

#### Scenario: A rendered camera TIFF still opens [open_as_camera_tiff]

- **WHEN** an RGB TIFF whose `Make` is `SONY` is opened with Open As and the TIFF format
- **THEN** a document opens with the TIFF's pixels
