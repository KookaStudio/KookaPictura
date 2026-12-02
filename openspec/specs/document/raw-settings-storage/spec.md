# document/raw-settings-storage Specification

## Purpose
Keeping a raw file's develop settings in the per-user Camera Raw database or a sidecar `.xmp`, chosen by preference, written by the raw open's OK and Done, with a database fallback for read-only folders (#401).

## Requirements

### Requirement: Raw settings are kept in a database or a sidecar by preference

Edit ▸ Preferences ▸ File Handling SHALL offer **Save Camera Raw Settings In**
with **Camera Raw Database** (the default) and **Sidecar ".XMP" Files**, kept
in the application preferences store. The database SHALL hold one XMP record per raw file, named by
the file's content hash, under `$XDG_DATA_HOME/kooka-pictura/Camera Raw/` (or
`~/.local/share/…` when the variable is unset). The sidecar SHALL be
`<stem>.xmp` beside the raw file; an existing `<stem>.XMP` SHALL be used
instead. A record SHALL be written to a temporary file in the same folder and
renamed over the old one. DNG settings SHALL be saved in the DNG itself.

#### Scenario: The preference persists [raw_store_preference]

- **WHEN** Sidecar ".XMP" Files is chosen in Preferences and the session is saved and loaded
- **THEN** the coordinator's store is Sidecar, and a fresh session's store is Camera Raw Database

#### Scenario: The database record follows the content [raw_store_database_by_content]

- **WHEN** settings with exposure 0.75 are saved to the database for a vendor raw `shot.orf`, and the same bytes are decoded from `moved.orf` in another folder
- **THEN** the record file is `<sha256>.xmp` in the database folder, no sidecar is written, the vendor raw's bytes are unchanged, and the seed of `moved.dng` has exposure 0.75

### Requirement: OK and Done write the settings; Cancel does not

In the Pictura Raw dialog of a raw open, OK SHALL write the dialog's settings
to the DNG itself or, for a vendor raw, to the preferred store, and then open the document. A **Done** button SHALL
write them and open nothing. Cancel and an open that shows no dialog SHALL
perform no settings write. Explicit Settings-menu commands publish when invoked. When the record is not already in the store, the base SHALL be
the record the seed came from, so its unknown keys are kept. The write SHALL
record the white balance as As Shot when Temperature and Tint equal the rounded
as-shot values, and otherwise as Custom in place of an unset or As Shot preset
(the dialog does not change the preset when a slider moves), keeping any other
preset.

#### Scenario: OK writes a sidecar and opens [raw_store_ok_writes]

- **WHEN** the store is Sidecar and a vendor raw is opened interactively, the dialog's exposure set to +1.00, and OK pressed
- **THEN** `<stem>.xmp` holds `crs:Exposure2012="+1.00"` and `crs:WhiteBalance="As Shot"`, and one document opens

#### Scenario: Done writes and opens nothing [raw_store_done_writes]

- **WHEN** the store is Camera Raw Database and a vendor raw dialog is closed with Done
- **THEN** no document opens and the database holds the file's record

#### Scenario: Cancel and non-interactive opens write nothing [raw_store_cancel_writes_nothing]

- **WHEN** one open is cancelled in the dialog and another runs without a dialog, with the store Sidecar
- **THEN** no sidecar exists and the database folder is empty

#### Scenario: A sidecar's unknown keys reach the database record [raw_store_keeps_seed_record]

- **WHEN** the store is Camera Raw Database, a sidecar holds `crs:Exposure2012="+1.00"` and an unknown `crs:LensProfileName`, and the settings are saved with exposure 0.5
- **THEN** the database record holds exposure 0.5 and the unknown property, and the sidecar is unchanged

#### Scenario: An edited white balance is recorded as Custom [raw_store_white_balance_label]

- **WHEN** settings with the As Shot preset, the as-shot tint, and a temperature 500 K above the as-shot value are saved
- **THEN** the record holds `crs:WhiteBalance="Custom"`

#### Scenario: OK embeds DNG settings and opens the document [dng_settings_ok]

- **WHEN** OK is pressed on a DNG with changed exposure in the dialog while Sidecar is preferred
- **THEN** the DNG contains the changed exposure, no external settings record is written, and one document opens

#### Scenario: Done embeds DNG settings and opens nothing [dng_settings_done]

- **WHEN** Done is pressed on a DNG while Camera Raw Database is preferred
- **THEN** the DNG contains the dialog settings and no document or external settings record is created

#### Scenario: An unavailable DNG cannot be overwritten [dng_settings_source_changes]

- **WHEN** the DNG changes outside the application after it was opened and the user tries to update its settings
- **THEN** the new file is left intact and the raw dialog retains the settings and shows the save error

### Requirement: A sidecar that cannot be written falls back to the database

When the sidecar is preferred but cannot be written, the record SHALL go to the
database and the status bar SHALL say the settings were saved in the Camera Raw
database. When neither can be written, the status bar SHALL warn that the
settings were not saved, and OK SHALL still open the document.

#### Scenario: A read-only folder falls back [raw_store_read_only_fallback]

- **WHEN** the store is Sidecar and the raw file's folder is read-only
- **THEN** the save reports a fallback, no sidecar exists, and the database holds the record

#### Scenario: Neither store writable warns and still opens [raw_store_unwritable_warns]

- **WHEN** the store is Sidecar, the folder is read-only, the database path is a regular file, and OK is pressed
- **THEN** the status bar message contains "not saved" and the document opens

### Requirement: Ignore DNG sidecars is persisted

File Handling preferences SHALL offer Ignore Sidecar ".XMP" Files for DNG files, off by default, and SHALL persist it across restarts.

#### Scenario: The Ignore Sidecar preference persists [dng_ignore_sidecar_preference]

- **WHEN** the preference is turned on and the application is restarted
- **THEN** it remains on; a fresh profile defaults to off

### Requirement: Camera Raw Settings can export the database record or update DNG previews

The Pictura Raw dialog for a raw open SHALL offer Export Settings To XMP when a database record exists. It SHALL copy that record's Camera Raw settings into the DNG's packet or the vendor raw's sidecar, retaining unrelated destination metadata. The Settings menu SHALL offer Update DNG Previews for a DNG file. That command SHALL refresh its embedded JPEG and thumbnail from the current dialog settings while leaving the stored settings packet and raw payload unchanged. The dialog SHALL stay open after either command and report errors.

#### Scenario: Export to XMP uses the database record [raw_export_settings]

- **WHEN** Export Settings To XMP is chosen for files whose database settings differ from the current dialog values
- **THEN** the database settings appear in the vendor raw sidecar or DNG packet and unrelated destination metadata remains

#### Scenario: Update DNG Previews refreshes the on-disk previews [raw_update_dng_previews]

- **WHEN** Update DNG Previews is chosen after an exposure change in an open DNG dialog
- **THEN** the thumbnail and JPEG reflect the exposure, the dialog remains open, and the existing settings packet is unchanged
