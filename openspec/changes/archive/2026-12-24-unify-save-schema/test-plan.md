# Test plan

| Scenario | Steps | Expected result | Coverage |
| --- | --- | --- | --- |
| `save-schema-bounds` | Restore extreme depths and JPEG 2000 values and submit typed extremes, then inspect the TGA header for submitted depth 272. Submit all JPEG modes and a custom matte, then save JPEG, PNG and TIFF fixtures | TGA 16–32 (272 writes 32 before narrowing), PICT 16 or 32, tile 0–32768, target 0–1048576. JPEG mode flags and matte match the selection. Compression and transparency reach the encoders | `tst_save_format_options::schemaBounds`, `pictura-app::save_schema_bounds`, `pictura-app::jpeg_raster_options`, `tst_save_format_options::jpegQualityChangesSize`, `tst_save_format_options::jpegFormatOption`, `tst_save_format_options::jpegMatte`, `tst_save_format_options::pngCompressionChangesSize`, `tst_save_format_options::tiffCompressionTag`, `tst_save_format_options::tiffTransparencyOffFlattens` |
| `save-schema-restore` | Read legacy TIFF code 1 and omitted fields | LZW and defaults | `tst_save_format_options::rememberedSettings`, `tst_save_format_options::schemaBounds` |
| `save-schema-once` | Stage a copy, single save and ordinary settings | Only transient JPEG 2000 gets a profile override | `pictura-app::jpeg2000_transient_controls`, `tst_jpeg2000_options::jpeg2000CopyKeepsSaveSettings` |
| `save-schema-catalog` | Compare every row and count with the codec | Matching ordinal, kind and suffix including DCS | `tst_save_format_catalog::everyDisplayedFormatResolvesItsPathAndKind` |
