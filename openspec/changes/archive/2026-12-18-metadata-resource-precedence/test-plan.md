# Test plan

| Scenario | Steps | Expected | Coverage |
|---|---|---|---|
| `metadata-precedence-xmp-empty-first` | Build a document with an empty XMP block then a well-formed packet carrying `dc:title`; read it through every reader; then edit with `set_xmp_values` and `set_xmp_packet`. | Every reader sees the title; both setters rewrite the second block; the first block's bytes are unchanged. | `pictura-codec::empty_first_xmp_yields_to_the_valid_packet`, `pictura-codec::xmp_setters_edit_the_picked_packet` |
| `metadata-precedence-exif-malformed-first` | Build a document with a non-empty, undecodable EXIF block then a TIFF with a Make tag; `read_metadata` and `raster_metadata`. | Make = ACME; raster EXIF = second block's bytes. | `pictura-codec::malformed_first_exif_yields_to_the_valid_block` |
| `metadata-precedence-iptc-malformed-first` | Build a document with a non-empty, undecodable IPTC block then an IIM object name; read; `set_iptc_fields`. | Read and raster use the second block; the edit lands there; the first block's bytes are unchanged. | `pictura-codec::malformed_first_iptc_yields_to_the_valid_block` |
| `metadata-precedence-fallback` | `metadata_resource` over lists of only malformed, only empty, and no blocks for each kind; `raster_metadata` of an all-empty document. | First non-empty, then first present, then none; no raster blocks for empty data. | `pictura-codec::precedence_rule_per_kind`, `pictura-codec::all_empty_blocks_embed_nothing` |
| `metadata-precedence-single` | Existing single-resource metadata, IPTC Extension, and raster tests. | Unchanged results. | `pictura-codec::gathers_exif_iptc_and_xmp`, `pictura-codec::decodes_exif_from_the_third_resource`, `pictura-codec::iptc_extension_rejects_non_utf8_packet` |
