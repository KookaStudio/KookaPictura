## ADDED Requirements

### Requirement: A TIFF raw's IFD0 may lie past the sniff prefix

`raw_ifd0_past_prefix` SHALL return the offset of IFD0 when the prefix holds a
TIFF or BigTIFF header whose IFD0 begins at or beyond the prefix's end, and
SHALL return nothing otherwise. `sniff_raw_ifd0` SHALL report whether a
DNG, NEF or ARW is named by that header together with the bytes read around
the returned offset, using IFD0's entry table and its `Make` value, so a
container whose IFD0 lies past the prefix is recognized without reading the
pixel data before IFD0. Any other input SHALL be reported as no raw container.

#### Scenario: A TIFF raw with IFD0 past the prefix is named [raw_sniff_ifd0]

- **WHEN** a synthetic DNG, a synthetic NEF and a synthetic ARW whose IFD0 lies past a 256 KiB prefix are passed as the prefix plus the bytes read around the offset `raw_ifd0_past_prefix` returns, in classic TIFF and BigTIFF and in either byte order
- **THEN** `raw_ifd0_past_prefix` returns the IFD0 offset, `sniff_raw_ifd0` reports each as a raw container, and a plain TIFF in the same shape is reported as none
