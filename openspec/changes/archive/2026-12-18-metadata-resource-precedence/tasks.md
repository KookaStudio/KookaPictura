# Tasks

## 1. Precedence helper

- [x] 1.1 Add `metadata/precedence.rs` with `MetadataKind` and `metadata_resource`, documenting the rule.
- [x] 1.2 Unit-test the rule once (parseable, non-empty, present, none) per kind.

## 2. Callers

- [x] 2.1 `read_metadata`, `xmp_properties`, `photoshop_rows`, and the IPTC Extension packet read use the helper.
- [x] 2.2 `set_iptc_fields`, `set_iptc_values`, `set_xmp_packet`, and `set_xmp_values` edit the helper's block in place.
- [x] 2.3 `raster_metadata` embeds the helper's EXIF, IPTC, and XMP blocks.

## 3. Coverage

- [x] 3.1 Duplicate-resource fixtures: empty-first XMP, malformed-first EXIF, malformed-first IPTC, all-malformed fallback.
