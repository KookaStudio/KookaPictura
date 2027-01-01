## ADDED Requirements

### Requirement: Open As refuses camera raw files

Open As offers no camera raw format. A camera raw file chosen with any offered format, including TIFF, whose signature many raw files share, SHALL be refused with the format mismatch message and SHALL NOT open its embedded preview. A TIFF without a sensor image SHALL NOT be refused because its metadata names a camera maker.

#### Scenario: A raw file is not opened as TIFF [open_as_refuses_raw]

- **WHEN** a DNG with an RGB preview, named `shot.dng`, and a copy named `shot.tif` are each opened with Open As and the TIFF format
- **THEN** each reports `format mismatch or damaged file.` and no document is added

#### Scenario: A rendered camera TIFF still opens [open_as_camera_tiff]

- **WHEN** an RGB TIFF whose `Make` is `SONY` is opened with Open As and the TIFF format
- **THEN** a document opens with the TIFF's pixels
