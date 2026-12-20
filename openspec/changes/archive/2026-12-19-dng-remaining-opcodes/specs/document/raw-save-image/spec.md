## MODIFIED Requirements

### Requirement: Save writes a DNG with the dialog's settings and keeps the dialog open

Accepting Save Options SHALL write the DNG on a worker under a cancellable
progress window, then show the result in the Pictura Raw dialog, which stays
open. No document SHALL open and the Camera Raw settings stores SHALL NOT be
written. The worker SHALL re-read the raw file and refuse it when its
content hash differs from the open's. The DNG SHALL hold:

- the mosaic plane read from the file, or its demosaiced camera RGB with
  Convert to Linear Image;
- the file's colour, crop, orientation, make and model;
- the dialog's settings as an XMP packet over the seed record, with the
  white-balance label of `document/raw-settings-storage`;
- previews developed with those settings;
- the raw file's bytes, with Embed Original Raw File.

These cases SHALL be saved as demosaiced camera RGB whatever Convert to
Linear Image says:

- A SuperCCD grid, since a mosaic DNG cannot carry the turned lattice. The
  RGB is upright.
- A non-RGB CFA, since the writer cannot carry its N-colour tags.
- A save with Use Lossy Compression, which is written with the
  `LossyJpeg` encoding.
- A linear DNG source (a lossy DNG among them), which has no mosaic. Its
  camera RGB is written as read.
- A Canon sRAW or mRAW CR2, which has no mosaic. Its camera RGB is written
  as read.
- A DNG with an `OpcodeList3` at a compatibility level below Camera Raw 5.4,
  since DNG versions before 1.3 cannot carry opcodes. The list is applied.

A mosaic save SHALL carry the source's `OpcodeList3` unchanged. Lists 1 and 2
are already applied to the written samples and SHALL NOT be written.

The file SHALL be written under a temporary name in the target folder and
renamed into place.

#### Scenario: Save from the dialog [raw_save_writes_dng]

- **WHEN** a DNG open's dialog clicks Save Image, Save Options is accepted with a new name and Convert to Linear Image, and the dialog is then cancelled
- **THEN** the new file exists and starts with `II*\0`, the dialog's status names it, no document opened, and the Camera Raw database is empty

#### Scenario: Saved contents [raw_save_dng_contents]

- **WHEN** a pending raw from a synthetic DNG is saved as a mosaic with exposure +0.50, a Medium preview and the original embedded
- **THEN** `read_dng` of the output equals `read_raw` of the source, `raw_xmp` of the output reads exposure 0.5, the preview IFD exists, and the embedded original equals the source bytes

#### Scenario: Linear contents [raw_save_dng_linear]

- **WHEN** the same pending raw is saved with Convert to Linear Image and no preview
- **THEN** `read_linear_dng` of the output equals the source's demosaiced camera RGB and there is no preview IFD

#### Scenario: A SuperCCD raw saves linear [raw_save_superccd_linear]

- **WHEN** a pending raw from a synthetic SuperCCD RAF is saved without Convert to Linear Image
- **THEN** `read_linear_dng` of the output equals the source's demosaiced, upright camera RGB

#### Scenario: A lossy save writes a linear lossy DNG [raw_save_lossy]

- **WHEN** the synthetic DNG's pending raw is saved with Use Lossy Compression and without Convert to Linear Image
- **THEN** the output's image IFD has compression 34892 and `read_linear_dng` reads it at the source's size

#### Scenario: A non-RGB CFA saves linear [raw_save_cmyg_linear]

- **WHEN** a pending raw from a synthetic CMYG DNG is saved without Convert to Linear Image
- **THEN** `read_linear_dng` of the output equals the source's demosaiced camera RGB

#### Scenario: A linear source saves with default options [raw_save_linear_source]

- **WHEN** a lossy DNG written by Save Image is reopened and saved again with every Save Options box off
- **THEN** the save succeeds, the output's image IFD has compression 7, and `read_linear_dng` of it equals the lossy DNG's camera RGB

#### Scenario: The dialog passes Use Lossy Compression [raw_save_lossy_dialog]

- **WHEN** a DNG open's dialog clicks Save Image and Save Options is accepted with Use Lossy Compression checked
- **THEN** the written file's image IFD has compression 34892

#### Scenario: An sRAW saves linear [raw_save_sraw_linear]

- **WHEN** a pending raw from a synthetic EOS 7D sRAW2 CR2 is saved without Convert to Linear Image
- **THEN** `read_linear_dng` of the output equals the sRAW's camera RGB as `read_cr2_sraw` reads it

#### Scenario: A mosaic save keeps list 3 [raw_save_opcode_list3]

- **WHEN** a pending raw from a synthetic DNG with an `OpcodeList2` gain map and an `OpcodeList3` vignette is saved as a mosaic at Camera Raw 6.6
- **THEN** the output's image IFD holds the source's `OpcodeList3` bytes and no `OpcodeList2`, and `read_dng` of the output equals `read_raw` of the source

#### Scenario: Old compatibility saves list 3 applied [raw_save_opcode_list3_old]

- **WHEN** the same pending raw is saved at Camera Raw 4.6 without Convert to Linear Image
- **THEN** `read_linear_dng` of the output equals the source's demosaiced camera RGB with its `OpcodeList3` applied, and the output holds no opcode list
