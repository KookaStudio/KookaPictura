# document/raw-smart-object Specification

## Purpose

Open a camera raw file as a Smart Object that keeps the raw data and its develop
settings, so the picture can be developed again at any time.

## Requirements

### Requirement: Shift on OK opens the raw file as a Smart Object

In the Pictura Raw dialog of a raw open, activating OK with Shift held SHALL
open a new 8-bit RGB document of the developed size with one embedded Smart
Object layer named after the file and one "Open" history state. The Smart
Object SHALL embed the raw file's bytes unchanged and carry the dialog's
settings as a Camera Raw smart filter. The settings SHALL be saved to the
file's settings store as OK without Shift saves them. While Shift is held the
OK button SHALL read "Open Object". When the raw file cannot be read again, or
its content changed since it was decoded, the open SHALL fail with a reason
and open no document.

#### Scenario: Shift+OK opens a Smart Object [raw_so_shift_ok]

- **WHEN** a synthetic 16 × 12 raw file is opened interactively and OK is clicked with Shift held
- **THEN** one 8-bit RGB 16 × 12 document opens with one history state and one embedded Smart Object layer whose payload equals the file, carrying one Camera Raw smart filter

#### Scenario: Shift renames the button [raw_so_button_label]

- **WHEN** Shift is pressed and released in the dialog of a raw open, and in the dialog of a layer
- **THEN** the raw open's OK reads "Open Object" only while Shift is down, and the layer dialog's OK does not change

#### Scenario: A changed file is refused [raw_so_changed_file]

- **WHEN** the raw file's bytes change between the decode and Shift+OK
- **THEN** the open fails with a reason and no document is built

### Requirement: An embedded raw source renders through the raw develop

The renderer SHALL decode an embedded raw payload and develop it with the
settings of the object's enabled raw develop filter: the white balance as
absolute, Exposure in linear light, and crop and rotation included. With that
filter hidden or deleted it SHALL develop at the as-shot white balance with no
other setting, except that a hidden filter's crop and rotation SHALL still
apply; deleting the filter SHALL refit the layer to the uncropped image at the
same scale and centre. The smart filter chain SHALL NOT apply the raw develop filter a
second time, and other smart filters SHALL apply over the developed pixels. A
layer that carries baked pixels and no raw develop filter SHALL keep rendering
those pixels. A payload that cannot be decoded SHALL draw nothing. A rendered
TIFF that only carries a camera's `Make` SHALL NOT count as a raw file.

#### Scenario: The render equals the plain develop [raw_so_render_matches_develop]

- **WHEN** a raw file is opened as a Smart Object with a changed Temperature and Exposure
- **THEN** the composite equals the plain develop with the same settings, reduced to 8 bits

#### Scenario: Hiding the filter shows the as-shot develop [raw_so_filter_hidden]

- **WHEN** the raw develop filter is hidden, then shown again
- **THEN** the composite equals the as-shot develop, then the develop with the stored settings

#### Scenario: Deleting a cropped filter uncovers the image [raw_so_filter_deleted]

- **WHEN** a raw develop filter whose crop halves the width is hidden, then deleted
- **THEN** the hidden filter's render keeps the crop, and after the delete the layer is twice as wide around the same centre on an unchanged canvas

#### Scenario: Other smart filters stack over the develop [raw_so_filters_stack]

- **WHEN** a second smart filter is added over the raw develop filter
- **THEN** the composite equals that filter applied to the developed pixels

#### Scenario: Imported baked pixels are kept [raw_so_imported_proxy]

- **WHEN** a layer has a raw payload, baked colour channels and an unmarked Camera Raw filter
- **THEN** the composite shows the baked pixels

#### Scenario: A camera TIFF is not a raw file [raw_so_camera_tiff]

- **WHEN** a Smart Object embeds a TIFF whose Make is Sony or Nikon and which holds no sensor image
- **THEN** the object is not treated as a raw Smart Object

### Requirement: Editing a raw Smart Object reopens Pictura Raw

Double-clicking the layer thumbnail, Edit Contents, Filter > Pictura Raw and
editing the Camera Raw filter row SHALL decode the embedded raw off the GUI
thread and show the Pictura Raw dialog in raw mode, with the absolute white
balance and the stored settings, without Done and Save Image. OK SHALL store
the settings and redevelop the layer as one "Pictura Raw" history state;
Cancel SHALL change nothing. Editing SHALL NOT write to a sidecar, the settings
database or any raw file. When the developed size changes, the layer SHALL
keep its scale and centre and the canvas SHALL keep its size. A document that
closes or changes while the dialog is open SHALL NOT be edited. OK SHALL show
the layer's smart filters again when the group was hidden. A layer that carries
baked pixels and no raw develop filter SHALL NOT be edited or reset: Edit
Contents SHALL report why and change nothing.

#### Scenario: Double-click reopens the stored settings [raw_so_reopen]

- **WHEN** a raw Smart Object stored with Temperature 4000 and Exposure +1 is double-clicked in the Layers panel
- **THEN** the dialog opens with a 2000–50000 Temperature control at 4000 and Exposure +1, without Done and Save Image, and no editor document opens

#### Scenario: OK redevelops in one step [raw_so_reedit_ok]

- **WHEN** the reopened dialog's Exposure is changed and accepted, then the step is undone
- **THEN** the layer redevelops with one more history state, no settings file is written, and Undo restores the earlier settings

#### Scenario: Cancel changes nothing [raw_so_reedit_cancel]

- **WHEN** the reopened dialog is cancelled
- **THEN** the history and the stored settings are unchanged

#### Scenario: Filter > Pictura Raw edits the raw [raw_so_filter_menu]

- **WHEN** Filter > Pictura Raw is run on a raw Smart Object
- **THEN** the dialog opens in raw mode with the stored settings

#### Scenario: A new crop keeps scale and centre [raw_so_reedit_crop]

- **WHEN** a raw Smart Object scaled to half size is re-edited with a crop to half its width
- **THEN** the layer is half as wide around the same centre and the canvas size is unchanged

#### Scenario: Imported settings are not overwritten [raw_so_imported_refused]

- **WHEN** a raw Smart Object with baked pixels and an unmarked Camera Raw filter is edited or reset
- **THEN** the edit is refused, and the filter and the pixels are unchanged

#### Scenario: A deleted filter can be added back [raw_so_edit_after_delete]

- **WHEN** the raw develop filter is deleted, the document is saved and reopened, and the layer is edited
- **THEN** the layer redevelops with the new settings

#### Scenario: An edit shows a hidden filter group [raw_so_reedit_hidden_group]

- **WHEN** the layer's smart filter group is hidden and an edit is accepted
- **THEN** the group is shown and the layer renders the new settings

### Requirement: Layer commands know the raw develop filter

Deleting the raw develop filter, and clearing the smart filters of a layer that
has one, SHALL run as a document job landing one history state. The filter's
Edit Smart Filter Blending Options SHALL be unavailable. Reset Transform SHALL
restore the developed size, and Convert to Layers SHALL be unavailable.

#### Scenario: Removing the filter runs as a job [raw_so_filter_remove_job]

- **WHEN** the raw develop filter is deleted from its row, undone, then cleared from the Layer menu
- **THEN** each removal runs as a document job and lands one history state

#### Scenario: The raw filter has no blending options [raw_so_filter_blending]

- **WHEN** the raw develop filter row's menu opens
- **THEN** Edit Smart Filter Blending Options is disabled and Edit Smart Filter is enabled

#### Scenario: Reset Transform restores the developed size [raw_so_reset_transform]

- **WHEN** a cropped, scaled raw Smart Object is reset
- **THEN** the layer has the cropped develop's size at the canvas origin, and Convert to Layers is disabled

### Requirement: A raw Smart Object survives a save

Saving as PSD or PSB and reopening SHALL keep the raw payload byte for byte,
the raw develop filter and its settings, and the rendered pixels. A re-edit
after reopening SHALL replace the stored settings, so a control that was reset
does not return. Export Contents SHALL write the raw file's bytes and offer its
own extension. Replacing the contents with a PSD SHALL remove the raw develop
filter.

#### Scenario: PSD round trip [raw_so_round_trip]

- **WHEN** a raw Smart Object document is written as a PSD and read back
- **THEN** the payload, the settings and the composite are equal to the original's

#### Scenario: A reset control stays reset [raw_so_reedit_after_reload]

- **WHEN** a reopened document's raw Smart Object with a crop is re-edited without one
- **THEN** the stored settings hold no crop, also after another save and reload

#### Scenario: Exporting the raw file [raw_so_export]

- **WHEN** a raw Smart Object made from `shot.orf` is asked for its export suffix and exported
- **THEN** the suffix is `orf` and the written file equals the original

#### Scenario: Replacing the contents drops the settings [raw_so_replace_contents]

- **WHEN** a raw Smart Object's contents are replaced with a PSD
- **THEN** the layer renders the PSD and has no raw develop filter
