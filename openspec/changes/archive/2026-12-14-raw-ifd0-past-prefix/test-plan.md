# Test plan

The change lets the raw sniff follow a TIFF header to an IFD0 that, its entry
table, or its `Make` value runs past the 256 KiB prefix. Codec tests build
pixels-first DNGs, NEFs and ARWs with the shared synthetic-file builders; the
app tests reuse the raw-open DNG fixture, whose samples precede IFD0.

| Scenario | Steps | Expected | Coverage |
|---|---|---|---|
| `raw_open_sniff` | Sniff the existing DNG, Sony TIFF, ORF, RW2, CR3, RAF, plain TIFF, Photoshop Raw and missing-path fixtures. | Only the raw containers are detected; the plain TIFF, pixels and missing path are not. | `pictura-app::raw_sniff_detects_by_signature` |
| `raw_open_sniff_past_prefix` | Sniff a pixels-first DNG (and, in the codec, a NEF and an ARW) whose IFD0 is past the first 256 KiB; open the DNG by path. | Each is detected as camera raw; the DNG opens through the raw open and the Pictura Raw dialog, not the raster route. | `pictura-app::raw_sniff_detects_past_prefix_ifd0`, `tst_raw_open::openPastPrefixIfd0`, `pictura-codec::sniff_raw_ifd0_names_a_past_prefix_nef_arw` |
| `raw_open_sniff_straddling_table` | Sniff and open a DNG whose IFD0 starts before the first 256 KiB but whose entry table runs past it. | It is detected as camera raw and opens through the raw open, not the raster route. | `pictura-app::raw_sniff_detects_straddling_ifd0`, `pictura-codec::sniff_raw_ifd0_reads_a_table_that_runs_past_the_prefix` |
| `raw_open_filter` | Read the Open dialog's filters. | The Camera Raw filter is listed and All Formats covers all eleven extensions. | `tst_raw_open::openFiltersListCameraRaw` |
| `raw_sniff_ifd0` | Build a pixels-first DNG, NEF and ARW in classic TIFF and BigTIFF and in both byte orders, plus a DNG whose table runs past the prefix; take the offset from `raw_ifd0_offset` and sniff a window around it; repeat on a plain TIFF. | `raw_ifd0_offset` returns the offset, `sniff_raw_ifd0` reports each raw container, and the plain TIFF is reported as none. | `pictura-codec::sniff_raw_ifd0_reads_a_past_prefix_dng`, `pictura-codec::sniff_raw_ifd0_names_a_past_prefix_nef_arw`, `pictura-codec::sniff_raw_ifd0_reads_a_table_that_runs_past_the_prefix` |
