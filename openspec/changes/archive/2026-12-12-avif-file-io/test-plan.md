# Test plan

Fixtures are made by ffmpeg with libaom (an encoder independent of rav1e) from
formula PNGs. `crates/pictura-codec/tests/fixtures/avif/README.md` records how.
Tests that compare with Pillow's AVIF decoder (libavif) self-skip when Pillow
lacks AVIF support. The inherited image-import scenarios keep their existing
coverage.

| Scenario | Steps | Expected | Coverage |
|---|---|---|---|
| `avif-open-8bit` | Decode the 8-bit 4:2:0 and 4:4:4 RGB fixtures and compare them with the formula source and with Pillow's decode. | 8-bit RGB document at the fixture size; pixels within tolerance of both. | `pictura-codec::avif_opens_8bit_fixtures` |
| `avif-open-high-depth` | Decode the 10-bit and 12-bit fixtures. | 16-bit document whose native samples match the 16-bit formula within tolerance. | `pictura-codec::avif_opens_high_depth_as_16bit` |
| `avif-open-alpha` | Decode the straight-alpha and premultiplied-alpha fixtures. | Alpha plane present; colour un-premultiplied; values within tolerance. | `pictura-codec::avif_opens_alpha_and_premultiplied` |
| `avif-open-gray` | Decode the 8-bit and 10-bit monochrome fixtures. | Grayscale document at 8 and 16 bits. | `pictura-codec::avif_opens_monochrome_as_grayscale` |
| `avif-open-grid-transform` | Decode the 2×2 grid fixture and the rotate, mirror and clean-aperture variants. | Stitched or oriented output at the declared size, matching the transformed formula. | `pictura-codec::avif_opens_grid_and_transforms` |
| `avif-open-icc` | Open an ICC-tagged fixture under Convert, Preserve and Off. | Converted to the working space, kept as the document profile, or discarded. | `pictura-app::avif_open_applies_profile_policy` |
| `avif-open-cicp` | Decode the P3, BT.2020 PQ and HLG CICP fixtures, and build profiles from CICP pairs. | Profile primaries and curve match the CICP values; code values unchanged. | `pictura-codec::avif_cicp_colour_is_tagged`, `pictura-color::from_cicp_matches_known_spaces` |
| `avif-open-metadata` | Decode a fixture with Exif and XMP items. | Image resources hold the EXIF TIFF block and the XMP packet. | `pictura-codec::avif_imports_exif_and_xmp` |
| `avif-signature` | Detect an AVIF under a `.png` name and a `heic`-brand HEIF under `.avif`. | The AVIF is detected; the HEIC is not. | `pictura-codec::avif_signature_needs_avif_brand`, `tst_avif::contentDeterminesFormat` |
| `avif-refusal` | Truncate a fixture at every byte, corrupt its boxes, give a sequence-only file and an over-budget `ispe`. | `None` with no panic; the over-budget file is refused before decoding. | `pictura-codec::avif_refuses_truncated_and_malformed`, `pictura-codec::avif_refuses_over_budget_before_decode`, `pictura-codec::avif_refuses_sequence_without_still` |
| `avif-save-near-lossless` | Save 8-bit RGBA, 8-bit Gray and 16-bit RGB documents near lossless and decode them. | Every 8-bit sample within one level; 16-bit samples on the 10-bit grid within one 10-bit step of the rounded source. | `pictura-codec::avif_near_lossless_8bit_within_one_step`, `pictura-codec::avif_near_lossless_16bit_within_one_10bit_step` |
| `avif-save-lossy` | Encode at quality 30 and 90, and at 4:2:0 and 4:4:4. | q30 file is smaller; `av1C` records the subsampling; error within each quality's bound. | `pictura-codec::avif_lossy_quality_and_chroma` |
| `avif-save-interop` | Decode our 8-bit and 10-bit RGB, RGBA and Gray output with Pillow. | Same size, mode and alpha; pixels within tolerance. | `pictura-codec::avif_output_reads_in_pillow` |
| `avif-save-metadata` | Save a document with a profile, EXIF and XMP, with embedding on and off; parse both files and read them with Pillow. | The first has `colr prof`, Exif and XMP items; the second has no profile. | `pictura-codec::avif_embeds_profile_exif_xmp` |
| `avif-save-deterministic` | Encode the same document twice. | Byte-identical files. | `pictura-codec::avif_encode_is_deterministic` |
| `avif-save-failure` | Save over an existing file with a failing write guard. | Error; destination bytes unchanged. | `pictura-codec::avif_guarded_save_preserves_destination` |
| `avif-workflow-import` | Open an AVIF, Open As AVIF on a `.dat` copy, and place it into a document. | Each shows the fixture's pixels with no Qt AVIF plugin. | `tst_avif::openOpenAsAndPlace` |
| `avif-options-dialog` | Choose AVIF in Save As, change Quality, Speed, Chroma and Near Lossless, and accept. | File written with those settings; Near Lossless disables Quality and Chroma; settings are remembered. | `tst_avif::optionsDialogDrivesSave`, `pictura-app::avif_save_options_parse_dialog_json` |
| `avif-options-cancel` | Cancel the AVIF Options dialog. | No file; path, modified state and history unchanged. | `tst_avif::optionsCancelWritesNothing` |
| `avif-plain-save` | Open an AVIF, edit it, and File > Save. | Rewritten as AVIF with the remembered settings. | `tst_avif::plainSaveReusesAvif` |
| `avif-external-interop` | Open saved 8-bit, 10-bit and transparent AVIF files in Firefox or Chrome and a desktop viewer. | Correct size, colours and transparency. | manual: needs independently installed browsers and viewers and a visual check |
| A supported file decodes to packed RGBA8888 | Open a representative supported image. | Correct pixels. | `tst_image_import::pictOpens` |
| `image-import-pict-decode` | Open a PICT. | Engine decoding succeeds. | `tst_image_import::pictOpens` |
| A Qt-decodable container unknown to the probe is imported | Open an unprobed Qt format. | Qt fallback succeeds. | `tst_image_import::unprobedFormatOpens` |
| An undecodable file is refused | Open a corrupt file. | No document is created. | `tst_image_import::badImageRefused` |
| The actual decoded allocation is capped | Review the post-decode budget guard. | Import rejects an oversized result before constructing a document. | manual: the production budget is 2 GiB and there is no bounded fixture whose decoder returns more than that from a smaller declared header |
| The decoded rows are copied in bulk | Inspect the bridge copy path during review. | Bulk row copies. | manual: copy granularity is a structural implementation property |
| Only the first frame is imported | Open an animated image. | The first frame is used. | `tst_image_import::firstFrameOnly` |
| `image-import-pcx-decode` | Open and place a PCX. | The engine supplies the pixels. | `tst_image_import::pcxOpensAndPlaces` |
| `image-import-avif-decode` | Hand an AVIF to the decode edge used by Place and Open. | The engine AVIF decoder supplies RGBA8888; Qt is not asked. | `tst_avif::openOpenAsAndPlace`, `pictura-app::decode_import_routes_avif_to_engine` |
