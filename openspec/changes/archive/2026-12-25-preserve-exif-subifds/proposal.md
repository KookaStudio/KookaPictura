# Proposal

## Why

Opening a JPEG loses its APP1 Exif block before PSD save. TIFF export also omits GPS and Interoperability directories (#808).

## What Changes

Carry JPEG Exif through document resources. Decode Interoperability separately from GPS and relocate both directories when writing and reopening TIFF. Preserve explicit metadata filtering.

## Capabilities

### New Capabilities

- `codec/exif-subifds` covers GPS and Interoperability preservation.

### Modified Capabilities

None.

## Impact

The Rust codec and metadata tests change. Ordinary saves retain location data. No UI, dependency or metadata policy changes.
