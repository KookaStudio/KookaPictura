# Test plan

ImageMagick writes the per-compression `yc-*` fixtures with the OpenEXR library,
and the library's own reader decodes them to the `*-reference.exr` RGB files.
`scripts/generate-exr-fixtures.py` writes the others itself. None of it uses the
`exr` crate, and the luminance/chroma tests need nothing installed.

| Scenario | Steps | Expected | Coverage |
|---|---|---|---|
| `exr-yc-colour` | Decode the ten YC files ImageMagick wrote, one per compression; compare with the OpenEXR library's decodes. | 32-bit RGB; within half-float rounding. | `pictura-codec::luma_chroma_matches_the_openexr_library` |
| `exr-yc-primaries` | Decode the Rec. 2020 YCA file; compare with the OpenEXR library's decode. | Same colours and alpha; linear Rec. 2020 profile. | `pictura-codec::luma_chroma_uses_the_files_primaries_and_alpha`, `pictura-color::luminance_weights_follow_the_primaries` |
| `exr-yc-sizes` | Decode a constant-hue file with a 15x11 display window and an offset 18x14 data window, and one with mixed pixel types. | Canvas 15x11; every pixel has the formula's colour. | `pictura-codec::luma_chroma_opens_odd_sizes`, `pictura-codec::luma_chroma_opens_mixed_pixel_types` |
| `exr-yc-full` | Decode the named full-resolution layer. | Each pixel follows the conversion formula. | `pictura-codec::luma_chroma_opens_a_full_resolution_layer`, `pictura-codec::zero_chroma_is_exactly_neutral` |
| `exr-yc-single` | Decode a ZIP file without `BY`; decode it and the mixed-type file with PIZ, PXR24, DWAA and DWAB in the header. | The first follows the formula with `BY` 0; the rest are refused by name. | `pictura-codec::luma_chroma_opens_with_one_chroma_channel`, `pictura-codec::luma_chroma_refuses_one_half_chroma_in_block_codecs` |
| `exr-yc-damaged` | Truncate at every byte; corrupt bytes in each compression; add a byte to a B44 and a B44A block; decode under a small budget. | Errors or a decoded image, never a crash; the added byte is refused. | `pictura-codec::luma_chroma_refuses_extra_bytes_in_a_b44_block`, `pictura-codec::luma_chroma_refuses_truncated_and_over_budget`, `pictura-codec::luma_chroma_survives_corruption` |
| `exr-yc-open` | File > Open on the odd-sized file; read a scene pixel. | 32-bit RGB with the stored colour. | `tst_exr::opensLuminanceChroma` |
| `exr-open-rgb` | Decode the half and float RGB fixtures. | 32-bit RGB; samples equal the formula. | `pictura-codec::exr_opens_half_and_float_rgb` |
| `exr-open-compression` | Decode the RLE, ZIPS, ZIP, PIZ, PXR24, B44 and DWAA fixtures. | Lossless exact, lossy within tolerance. | `pictura-codec::exr_opens_every_compression` |
| `exr-open-tiled` | Decode the tiled and mip-mapped fixtures. | Full-resolution formula image. | `pictura-codec::exr_opens_tiled_and_mipmapped` |
| `exr-open-alpha` | Decode the premultiplied and the opaque RGBA files. | Straight colour; opaque file gives a locked Background. | `pictura-codec::exr_opens_alpha_as_straight` |
| `exr-open-gray` | Decode the luminance fixture. | 32-bit Grayscale. | `pictura-codec::exr_opens_luminance_as_grayscale` |
| `exr-open-window` | Decode the offset data-window fixture. | Canvas is the display window; layer offset; transparent outside. | `pictura-codec::exr_places_the_data_window` |
| `exr-open-nonfinite` | Decode NaN and infinities. | 0 and ±65504. | `pictura-codec::exr_replaces_non_finite_samples` |
| `exr-refuse-malformed` | Truncate at every byte; corrupt header, table and block-leader bytes and a sample of the pixel data, for every codec. | Errors or a decoded image, never a crash or a huge allocation. | `pictura-codec::exr_refuses_truncated_and_survives_corrupt`, `pictura-codec::exr_survives_corrupt_rle`, `pictura-codec::exr_survives_corrupt_piz`, `pictura-codec::exr_survives_corrupt_b44`, `pictura-codec::exr_survives_corrupt_dwaa` |
| `exr-refuse-budget` | Decode under a small budget and with a giant tile size. | Refused before pixels are read. | `pictura-codec::exr_refuses_over_budget` |
| `exr-refuse-unsupported` | Decode a subsampled colour channel, an odd luminance/chroma window, deep and depth-only files; open all but the odd one. | Refused; the message names the feature. | `pictura-codec::exr_names_unsupported_features`, `tst_exr::refusalNamesTheReason` |
| `exr-refuse-place` | Place a file with a subsampled colour channel and a deep file. | The summary names each with its reason. | `tst_exr::refusedPlaceNamesTheReason` |
