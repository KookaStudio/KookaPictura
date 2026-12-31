# Test plan

`scripts/generate-exr-fixtures.py` writes the fixtures with its own encoder, and
ImageMagick (the OpenEXR library) recompresses one of them, so neither depends
on the `exr` crate. The ImageMagick check of our output self-skips without
`magick`.

| Scenario | Steps | Expected | Coverage |
|---|---|---|---|
| `exr-open-rgb` | Decode the half and float RGB fixtures. | 32-bit RGB; samples equal the formula. | `pictura-codec::exr_opens_half_and_float_rgb` |
| `exr-open-compression` | Decode the RLE, ZIPS, ZIP, PIZ, PXR24, B44 and DWAA fixtures. | Lossless exact, lossy within tolerance. | `pictura-codec::exr_opens_every_compression` |
| `exr-open-tiled` | Decode the tiled and mip-mapped fixtures. | Full-resolution formula image. | `pictura-codec::exr_opens_tiled_and_mipmapped` |
| `exr-open-alpha` | Decode the premultiplied and the opaque RGBA files. | Straight colour; opaque file gives a locked Background. | `pictura-codec::exr_opens_alpha_as_straight` |
| `exr-open-gray` | Decode the luminance fixture. | 32-bit Grayscale. | `pictura-codec::exr_opens_luminance_as_grayscale` |
| `exr-open-window` | Decode the offset data-window fixture. | Canvas is the display window; layer offset; transparent outside. | `pictura-codec::exr_places_the_data_window` |
| `exr-open-nonfinite` | Decode NaN and infinities. | 0 and ±65504. | `pictura-codec::exr_replaces_non_finite_samples` |
| `exr-open-multipart` | Decode and open the two-part fixture. | Colour part opens; omissions named in the status bar. | `pictura-codec::exr_opens_main_image_and_lists_omissions`, `tst_exr::omissionsAreReported` |
| `exr-open-layer` | Decode the prefixed-layer fixture. | First layer opens. | `pictura-codec::exr_opens_first_named_layer` |
| `exr-open-colour` | Decode files with and without chromaticities; round trip linear profiles. | Linear profile with those primaries. | `pictura-codec::exr_tags_linear_chromaticities`, `pictura-color::linear_profiles_round_trip_chromaticities` |
| `exr-open-policy` | Open under Convert, Preserve and Off. | Same samples and profile. | `pictura-app::exr_open_ignores_the_profile_policy` |
| `exr-refuse-malformed` | Truncate at every byte; corrupt header, table and block-leader bytes and a sample of the pixel data, for every codec. | Errors or a decoded image, never a crash or a huge allocation. | `pictura-codec::exr_refuses_truncated_and_survives_corrupt`, `pictura-codec::exr_survives_corrupt_rle`, `pictura-codec::exr_survives_corrupt_piz`, `pictura-codec::exr_survives_corrupt_b44`, `pictura-codec::exr_survives_corrupt_dwaa` |
| `exr-refuse-budget` | Decode under a small budget and with a giant tile size. | Refused before pixels are read. | `pictura-codec::exr_refuses_over_budget` |
| `exr-refuse-unsupported` | Decode and open subsampled, deep and depth-only files. | Refused; the message names the feature. | `pictura-codec::exr_names_unsupported_features`, `tst_exr::refusalNamesTheReason` |
| `exr-save-roundtrip` | Save float RGB and Gray in each lossless compression, and half. | Identical; half is nearest. | `pictura-codec::exr_lossless_round_trips` |
| `exr-save-alpha` | Save and reopen partial alpha. | Alpha identical; colour within rounding. | `pictura-codec::exr_alpha_round_trips` |
| `exr-save-lossy` | Save B44, B44A, DWAA and DWAB. | Reopens within tolerance. | `pictura-codec::exr_lossy_round_trips` |
| `exr-save-linear` | Save untagged and Adobe RGB documents with values above 1. | Linear samples; matching chromaticities. | `pictura-codec::exr_save_linearises`, `pictura-color::linearizer_extends_past_white` |
| `exr-save-interop` | Read our output with ImageMagick. | Same size and values. | `pictura-codec::exr_output_reads_in_imagemagick` |
| `exr-save-safe` | Save twice; save over a file with a failing guard. | Identical files; target unchanged. | `pictura-codec::exr_save_is_deterministic_and_guarded` |
| `exr-workflow-open` | Open, Open As on a `.dat` copy, Place. | Each shows the image. | `tst_exr::openOpenAsAndPlace` |
| `exr-options` | Drive the dialog, save, and cancel. | File uses the choice; remembered; cancel writes nothing. | `tst_exr::optionsDialogDrivesSave`, `tst_exr::optionsCancelWritesNothing`, `pictura-app::exr_save_options_from_dialog` |
| `exr-plain-save` | Open a copy, edit, File > Save, reopen. | OpenEXR with the edit. | `tst_exr::plainSaveRewritesExr` |
| `exr-save-depth` | Save an 8-bit document as `.exr` by each route. | Message; no file written. | `tst_exr::otherDepthsAreRefused` |
| `exr-external` | Exchange files with Photoshop, Krita or Blender. | Same brightness, colour, transparency. | manual: needs independently installed applications and a visual check |
| `hdr-display-precision` | Show a dark ramp in a linear document. | Every sRGB level in range appears. | `pictura-app::linear_shadows_do_not_band` |
| A supported file decodes to packed RGBA8888 | Open a representative supported image. | Correct pixels. | `tst_image_import::pictOpens` |
| `image-import-pict-decode` | Open a PICT. | Engine decoding succeeds. | `tst_image_import::pictOpens` |
| A Qt-decodable container unknown to the probe is imported | Open an unprobed Qt format. | Qt fallback succeeds. | `tst_image_import::unprobedFormatOpens` |
| An undecodable file is refused | Open a corrupt file. | No document is created. | `tst_image_import::badImageRefused` |
| The actual decoded allocation is capped | Review the post-decode budget guard. | An oversized result is rejected before a document is built. | manual: the production budget is 2 GiB and there is no bounded fixture whose decoder returns more than that from a smaller declared header |
| The decoded rows are copied in bulk | Inspect the bridge copy path during review. | Bulk row copies. | manual: copy granularity is a structural implementation property |
| Only the first frame is imported | Open an animated image. | The first frame is used. | `tst_image_import::firstFrameOnly` |
| `image-import-pcx-decode` | Open and place a PCX. | The engine supplies the pixels. | `tst_image_import::pcxOpensAndPlaces` |
| `image-import-iff-decode` | Open and place an IFF. | The engine supplies the pixels. | `tst_image_import::iffOpensAndPlaces` |
| `image-import-avif-decode` | Hand an AVIF to the decode edge. | The engine supplies the pixels. | `tst_avif::openOpenAsAndPlace`, `pictura-app::decode_import_routes_avif_to_engine` |
| `image-import-exr-decode` | Hand an OpenEXR file to the decode edge. | sRGB-encoded RGBA8888, clipped at white. | `pictura-app::decode_import_routes_exr_to_engine`, `tst_exr::openOpenAsAndPlace` |
