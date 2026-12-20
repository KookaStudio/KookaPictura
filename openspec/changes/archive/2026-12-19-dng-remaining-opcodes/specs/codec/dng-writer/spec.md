## ADDED Requirements

### Requirement: A mosaic DNG carries the source's OpcodeList3

`DngWrite` SHALL carry an `opcode_list3` byte list. When the list is not
empty and the pixels are a mosaic, `write_dng` SHALL write it unchanged as `OpcodeList3` (tag 51022)
in the full-resolution IFD. Such a write at a compatibility level below
DNG 1.3 SHALL fail with `PsdError::Invalid`. A linear write SHALL write no
opcode list.

#### Scenario: List 3 round trip [dng_write_opcode_list3]

- **WHEN** a 40 × 30 mosaic with an `OpcodeList3` holding a `FixVignetteRadial` is written at Camera Raw 6.6, then at Camera Raw 4.6
- **THEN** the first file's image IFD holds tag 51022 byte for byte, `read_dng` of it returns the written samples, and `demosaic` of that equals the demosaic of the source image with its list; the second write fails with `PsdError::Invalid`
