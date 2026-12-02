# Test plan

Tests listed for PCX are to be written before implementation. The inherited import scenarios retain their existing contract and coverage; PCX-specific scenarios add tests.

| Scenario | Steps | Expected result | Coverage |
| --- | --- | --- | --- |
| `pcx-read-indexed` | Decode hand-checked packed and planar fixtures, including odd widths, padding, multi-bit planar layouts and asymmetric per-plane indices. | Exact colors and size. | `pictura-codec::pcx_read_indexed`, `pictura-codec::pcx_multibit_planes_use_successive_low_to_high_groups`, `pictura-codec::pcx_reads_pillow_fixtures` |
| `pcx-read-legacy-palettes` | Decode CGA/EGA and version-3 fixtures using independent expectations. | Correct palette colors. | `pictura-codec::pcx_read_legacy_palettes`, `pictura-codec::pcx_default_palettes_are_selected_by_version`, `pictura-codec::pcx_explicit_palettes_take_precedence_even_when_black_or_gray_flagged` |
| `pcx-read-vga-gray` | Decode VGA palette and grayscale fixtures. | Exact samples and colors. | `pictura-codec::pcx_read_vga_gray`, `pictura-codec::pcx_grayscale_without_palette_uses_ramp`, `pictura-codec::pcx_grayscale_pixel_marker_is_not_a_palette` |
| `pcx-read-rgb` | Decode RGB with padded planes and RLE crossing a plane. | Exact channels and dimensions. | `pictura-codec::pcx_read_rgb` |
| `pcx-refuse-malformed` | Try invalid bounds, budget, row, packet and palette. | Error without panic. | `pictura-codec::pcx_refuse_malformed`, `pictura-codec::pcx_refuses_undocumented_planes_borrowed_palette_and_combined_budget` |
| `pcx-refuse-fourth-plane` | Decode unmarked four-plane eight-bit input at the codec and application edges with a Qt PCX plugin available. | Unsupported without interpreting alpha or falling back to Qt. | `pictura-codec::pcx_refuse_fourth_plane`, `tst_image_import::pcxFourthPlaneRefused` |
| `pcx-write-indexed` | Save and independently decode indexed and grayscale. | Exact colors and size. | `pictura-codec::pcx_write_indexed`, `pictura-codec::pcx_write_grayscale`, `pictura-codec::pcx_writes_lossless_low_depth_and_wide_packed_rows`, `pictura-codec::pcx_writes_vga_palette_for_large_indices` |
| `pcx-write-rgb` | Save and independently decode translucent RGB. | Matches white composite. | `pictura-codec::pcx_write_rgb` |
| `pcx-write-limits` | Save over-limit dimensions and invalid data. | Error and original file intact. | `pictura-codec::pcx_write_limits` |
| `pcx-write-deterministic` | Encode the same source twice. | Identical bytes. | `pictura-codec::pcx_write_deterministic` |
| A recognized header yields declared metadata | Probe known headers. | Declared metadata. | `pictura-codec::recognizes_each_container_header` |
| `image-import-pict` | Probe PICT headers. | PICT dimensions. | `pictura-codec::recognizes_a_pict_header` |
| A declared dimension over the maximum is refused | Probe oversized dimensions. | Dimension error. | `pictura-codec::refuses_dimension_over_budget_naming_the_limit` |
| An estimated allocation over budget is refused | Probe oversized allocation. | Allocation error. | `pictura-codec::refuses_allocation_over_budget_naming_the_limit` |
| An unrecognized container is reported as unknown | Probe unknown bytes. | Unknown error. | `pictura-codec::refuses_unknown_and_truncated_without_panicking` |
| A truncated header is refused | Probe truncated header. | Error without panic. | `pictura-codec::refuses_unknown_and_truncated_without_panicking` |
| `image-import-pcx` | Probe PCX and budget violations. | Correct metadata or error. | `pictura-codec::recognizes_a_pcx_header` |
| A supported file decodes to packed RGBA8888 | Open representative supported image. | Correct pixels. | `tst_image_import::pictOpens` |
| `image-import-pict-decode` | Open PICT. | Engine decoding succeeds. | `tst_image_import::pictOpens` |
| A Qt-decodable container unknown to the probe is imported | Open an unprobed Qt format. | Qt fallback succeeds. | `tst_image_import::unprobedFormatOpens` |
| An undecodable file is refused | Open corrupt file. | No document created. | `tst_image_import::badImageRefused` |
| The actual decoded allocation is capped | Review the post-decode budget guard and the Qt decoder's existing size limit. | Import rejects an oversized result before constructing a document. | manual: the production budget is 2 GiB and there is no bounded fixture whose decoder returns more than that from a smaller declared header |
| The decoded rows are copied in bulk | Inspect bridge copy path during review. | Bulk row copies. | manual: copy granularity is a structural implementation property |
| Only the first frame is imported | Open animated image. | First frame is used. | `tst_image_import::firstFrameOnly` |
| `image-import-pcx-decode` | Open and place a PCX without a Qt PCX plugin. | Engine supplies pixels in both workflows. | `tst_image_import::pcxOpensAndPlaces` |
| `pcx-workflow-import` | Open, Open As and place independently characterized PCX files without a Qt PCX plugin. | Expected pixels appear in each workflow. | `tst_image_import::pcxOpensAndPlaces`, `tst_import_pdf::openAsPcx`, `tst_image_import::pcxIndexedOpenSave` |
| `pcx-workflow-save` | Save representable PCX through each applicable application save route and independently decode each result. | Correct dimensions and pixels in each destination. | `tst_save_gif_copy::pcxSaveRoutes`, `tst_image_import::pcxIndexedOpenSave`, `pictura-app::pcx_open_save_preserves_duplicate_palette_indices`, `pictura-app::pcx_open_save_preserves_grayscale`, `pictura-codec::pcx_write_rgb` |
| `pcx-workflow-conversion` | Save transparent, 16-bit, or non-sRGB-profiled content, inspect the disclosure and cancel; verify sRGB does not trigger a profile warning. | Conversion and profile omission are explained before writing; document and destination remain unchanged. | `tst_save_format_options::pcxConversionCancellation`, `pictura-app::pcx_transparency_detection_uses_composited_alpha` |
| `pcx-workflow-atomic` | Induce a PCX save failure after choosing an existing destination. | Failure is reported and destination bytes remain unchanged. | `tst_save_gif_copy::pcxSaveFailurePreservesDestination`, `pictura-codec::pcx_guarded_save_preserves_existing_destination` |
| `pcx-external-interop` | Save representative indexed and RGB files, open them in an independent desktop editor, and compare size and colors. | Both files display their source dimensions and colors. | manual: requires an independently installed desktop image editor and visual inspection |
