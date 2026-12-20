## MODIFIED Requirements

### Requirement: Save for Web & Devices dialog

File > Save for Web (Ctrl+Alt+Shift+S) SHALL open a dialog on the
flattened document offering GIF, JPEG, PNG-8, PNG-24, and WBMP with their
settings, CS6's presets, Image Size, and Original / Optimized / 2-Up / 4-Up
previews showing the optimised file's size and download time. The dialog SHALL
also show a Color Table for GIF and PNG-8 and a Metadata menu. Save SHALL write
the optimised file, or open Save Optimized As when the document has user
slices. Done SHALL keep the active pane's format and settings as the next
default Optimized pane and SHALL keep the Metadata choice; the other 4-Up
variants SHALL NOT be persisted.

#### Scenario: Optimise, resize, save, remember

- **WHEN** the `tst_save_for_web` test opens the dialog, reads the default GIF, switches formats and settings, halves the size, picks JPEG Low, saves, chooses PNG-24, clicks Done, and reopens it
- **THEN** the GIF decodes with its clear corner, JPEG at quality 10 is smaller than at 100, PNG-8 keeps to its colour table, PNG-24 without transparency lays the corner over white, WBMP has its header, the image is 32 x 24, the preset sets JPEG at 10, the saved file is the optimised bytes, and the reopened dialog shows PNG-24

#### Scenario: The new surfaces appear for their formats [sfw-dialog-surfaces]

- **WHEN** the dialog is opened and GIF, PNG-8, JPEG, and PNG-24 are selected in turn
- **THEN** the Color Table is present only for GIF and PNG-8, the Metadata menu is present for every format, and all four preview tabs are enabled

## ADDED Requirements

### Requirement: Responsive web optimization preview

Large Save for Web previews SHALL update asynchronously from the active slice and currently visible pane settings. Superseded work SHALL NOT publish stale pixels or editable palette entries. Saving SHALL use the actual output resolution and current settings independently of any running preview.

#### Scenario: Rapidly changing the active slice [sfw_async_preview]

- **WHEN** the slice and format of a large image are changed repeatedly
- **THEN** the controls stay responsive, only the latest palette and result are shown, and export uses exact current settings

### Requirement: Opening Save for Web

The File menu SHALL show Save for Web and retain the existing command and shortcut. The optimization dialog SHALL block input to its parent without darkening it.

#### Scenario: Open the web optimization dialog [sfw_dialog_launch]

- **WHEN** Save for Web is invoked from the File menu
- **THEN** the optimization dialog opens under the Save for Web title without a dimmed background
