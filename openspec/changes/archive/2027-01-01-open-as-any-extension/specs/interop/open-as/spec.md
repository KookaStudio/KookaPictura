## ADDED Requirements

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
