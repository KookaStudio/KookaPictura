# Test plan

Tests listed for IFF are to be written before implementation. The inherited import scenarios retain their existing contract and coverage; IFF-specific scenarios add tests.

| Scenario | Steps | Expected result | Coverage |
| --- | --- | --- | --- |
| `iff-read-indexed` | Decode uncompressed and ByteRun1 indexed fixtures with padded rows, varying planes and CMAP entries. | Exact dimensions and colors. | `pictura-codec::iff_read_indexed_fixture`, `pictura-codec::iff_read_uncompressed_and_padding`, `pictura-codec::iff_reads_generated_indexed_fixture` |
| `iff-read-amiga-modes` | Decode generated EHB, HAM6 and HAM8 fixtures. | Colors match the palette, half-bright and hold-and-modify rules. | `pictura-codec::iff_read_ehb_fixture`, `pictura-codec::iff_read_ham6_fixture`, `pictura-codec::iff_read_ham8_fixture` |
| `iff-read-alpha` | Decode mask-plane and transparent-color fixtures. | Mask-zero and transparent-color pixels are transparent; others opaque. | `pictura-codec::iff_mask_plane_and_transparent_color_set_alpha` |
| `iff-read-default-palette` | Decode ILBM files without CMAP. | Monochrome and grayscale defaults produce expected colors. | `pictura-codec::iff_missing_cmap_uses_grayscale_default` |
| `iff-refuse-malformed` | Try truncated headers/chunks, bad lengths, bad packets, lasso and over-budget dimensions. | Error without panic or excessive allocation. | `pictura-codec::iff_refuses_malformed_and_truncated`, `pictura-codec::iff_refuses_budget_and_lasso` |
| `iff-refuse-unsupported` | Decode unsupported compression, form types, HAM plane counts and deep images. | Unsupported error. | `pictura-codec::iff_refuses_unsupported_variants` |
| `iff-write-indexed` | Save indexed, grayscale and RGB-exact sources and decode independently. | Exact colors and dimensions. | `pictura-codec::iff_write_indexed_preserves_palette`, `pictura-codec::iff_write_grayscale`, `pictura-codec::iff_write_rgb_exact_palette` |
| `iff-write-rgb` | Save transparent and more-than-256-color RGB sources. | White composite or adaptive palette output, no alpha plane. | `pictura-codec::iff_write_rgb_transparency_over_white`, `pictura-codec::iff_write_rgb_quantizes_over_256` |
| `iff-write-limits` | Save zero, oversized and guarded destinations. | Error and existing destination intact. | `pictura-codec::iff_write_limits`, `pictura-codec::iff_guarded_save_preserves_existing_destination` |
| `iff-write-deterministic` | Encode the same source twice. | Identical bytes. | `pictura-codec::iff_write_deterministic` |
| `iff-workflow-import` | Open, Open As and Place generated indexed IFF files without a Qt IFF plugin. | Expected pixels appear in each workflow. | `tst_image_import::iffOpensAndPlaces`, `tst_import_pdf::openAsIff`, `pictura-app::iff_open_save_preserves_indexed` |
| `iff-workflow-save` | Save representable IFF through Save, Save As and Save a Copy and independently decode each result. | Correct dimensions and pixels in each destination. | `tst_save_gif_copy::iffSaveRoutes`, `tst_image_import::iffIndexedOpenSave`, `pictura-app::iff_open_save_preserves_indexed` |
| `iff-workflow-conversion` | Save transparent, 16-bit or non-sRGB content, inspect the disclosure and cancel. | Conversion explained before writing; document and destination unchanged. | `tst_save_format_options::iffConversionCancellation` |
| `iff-workflow-atomic` | Induce an IFF save failure after choosing an existing destination. | Failure reported and destination bytes unchanged. | `tst_save_gif_copy::iffSaveFailurePreservesDestination` |
| `iff-external-interop` | Save representative indexed ILBM, open in an independent desktop editor and compare size and colors. | Dimensions and visible colors match. | manual: requires an independently installed desktop image editor and visual inspection |
| A recognized header yields declared metadata | Probe known headers. | Declared metadata. | `pictura-codec::recognizes_each_container_header` |
| `image-import-pict` | Probe PICT headers. | PICT dimensions. | `pictura-codec::recognizes_a_pict_header` |
| A declared dimension over the maximum is refused | Probe oversized dimensions. | Dimension error. | `pictura-codec::refuses_dimension_over_budget_naming_the_limit` |
| An estimated allocation over budget is refused | Probe oversized allocation. | Allocation error. | `pictura-codec::refuses_allocation_over_budget_naming_the_limit` |
| An unrecognized container is reported as unknown | Probe unknown bytes. | Unknown error. | `pictura-codec::refuses_unknown_and_truncated_without_panicking` |
| A truncated header is refused | Probe truncated header. | Error without panic. | `pictura-codec::refuses_unknown_and_truncated_without_panicking` |
| `image-import-pcx` | Probe PCX and budget violations. | Correct metadata or error. | `pictura-codec::recognizes_a_pcx_header` |
| `image-import-iff` | Probe IFF and budget violations. | Correct metadata or error. | `pictura-codec::recognizes_an_iff_header` |
| A supported file decodes to packed RGBA8888 | Open representative supported image. | Correct pixels. | `tst_image_import::pictOpens` |
| `image-import-pict-decode` | Open PICT. | Engine decoding succeeds. | `tst_image_import::pictOpens` |
| A Qt-decodable container unknown to the probe is imported | Open an unprobed Qt format. | Qt fallback succeeds. | `tst_image_import::unprobedFormatOpens` |
| An undecodable file is refused | Open corrupt file. | No document created. | `tst_image_import::badImageRefused` |
| The actual decoded allocation is capped | Review the post-decode budget guard and the Qt decoder's existing size limit. | Import rejects an oversized result before constructing a document. | manual: the production budget is 2 GiB and there is no bounded fixture whose decoder returns more than that from a smaller declared header |
| The decoded rows are copied in bulk | Inspect bridge copy path during review. | Bulk row copies. | manual: copy granularity is a structural implementation property |
| Only the first frame is imported | Open animated image. | First frame is used. | `tst_image_import::firstFrameOnly` |
| `image-import-pcx-decode` | Open and place a PCX without a Qt PCX plugin. | Engine supplies pixels in both workflows. | `tst_image_import::pcxOpensAndPlaces` |
| `image-import-iff-decode` | Open and place an IFF without a Qt IFF plugin. | Engine supplies pixels in both workflows. | `tst_image_import::iffOpensAndPlaces` |
| `image-import-avif-decode` | Open an AVIF without a Qt AVIF plugin. | Engine supplies pixels. | `tst_avif::openOpenAsAndPlace` |
