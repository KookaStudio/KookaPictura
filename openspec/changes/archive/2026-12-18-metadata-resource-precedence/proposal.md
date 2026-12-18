# Proposal

## Why

A document can carry more than one EXIF (1058/1059), IPTC-IIM (1028), or XMP
(1060) image resource, or an empty or malformed block ahead of a good one.
Today each scan in `pictura-codec` picks its block by its own rule:
`read_metadata` skips parsed-empty blocks, `xmp_properties` and the XMP
setters take the first block present, and `raster_metadata` takes the first
non-empty bytes. File Info, the XMP property view, and a JPEG/TIFF save can
therefore each read or edit a different block (#1348).

## What Changes

- **One precedence rule.** A single helper picks the block of a metadata kind:
  the first parseable block, else the first non-empty block, else the first
  block present. Parseable means EXIF or IPTC data that decodes to at least
  one entry, and XMP that is valid UTF-8 and a well-formed packet with an
  `rdf:Description`.
- **Every metadata scan uses it.** `read_metadata`, `xmp_properties`,
  `photoshop_rows`, the IPTC Extension rows, `raster_metadata`,
  `set_iptc_fields`, `set_iptc_values`, `set_xmp_packet`, and
  `set_xmp_values` all name the same block. Setters replace only that block;
  other duplicates stay byte-for-byte.
- **Out of scope.** The document-version XMP mirror keeps its own
  owned-record rule.

## Capabilities

### Modified Capabilities

- `codec/psd-file-info`: adds the duplicate-resource precedence requirement.

## Impact

- Rust: new `crates/pictura-codec/src/metadata/precedence.rs`; callers in
  `metadata.rs`, `metadata/iptc_extension.rs`, and `raster_metadata/mod.rs`.
- No app, UI, or tracker change: single-resource documents behave as before.
