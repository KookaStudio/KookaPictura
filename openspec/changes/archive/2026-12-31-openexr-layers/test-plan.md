# Test plan

`scripts/generate-exr-fixtures.py` writes the fixtures without the `exr` crate,
from the formulas the tests compare against.

| Scenario | Steps | Expected | Coverage |
|---|---|---|---|
| `exr-open-rgb` | Decode the half and float RGB fixtures. | 32-bit RGB; samples equal the formula. | `pictura-codec::exr_opens_half_and_float_rgb` |
| `exr-open-compression` | Decode the RLE, ZIPS, ZIP, PIZ, PXR24, B44 and DWAA fixtures. | Lossless exact, lossy within tolerance. | `pictura-codec::exr_opens_every_compression` |
| `exr-open-tiled` | Decode the tiled and mip-mapped fixtures. | Full-resolution formula image. | `pictura-codec::exr_opens_tiled_and_mipmapped` |
| `exr-open-alpha` | Decode the premultiplied and the opaque RGBA files. | Straight colour; opaque file gives a locked Background. | `pictura-codec::exr_opens_alpha_as_straight` |
| `exr-open-gray` | Decode the luminance fixture. | 32-bit Grayscale. | `pictura-codec::exr_opens_luminance_as_grayscale` |
| `exr-open-window` | Decode the offset data-window fixture. | Canvas is the display window; layer offset; transparent outside. | `pictura-codec::exr_places_the_data_window` |
| `exr-open-nonfinite` | Decode NaN and infinities. | 0 and ±65504. | `pictura-codec::exr_replaces_non_finite_samples` |
| `exr-layers-parts` | Decode a file with depth, RGBA, small tiled RGB, oversized luminance and luminance/chroma parts. | Four named layers at their data windows with the stored samples; only the main one visible; the depth channel reported. | `pictura-codec::exr_opens_parts_as_layers` |
| `exr-layers-groups` | Decode a single part with RGB, `Albedo`, `spec`, a vector `N` and `Z`. | Three layers, the unprefixed one at the bottom; `N` and `Z` reported. | `pictura-codec::exr_opens_channel_groups_as_layers` |
| `exr-layers-vector` | Decode a file with an unprefixed vector part and an RGB part, and one with the vector alone. | RGB image with the vector reported; then a Grayscale image of `Y`. | `pictura-codec::exr_leaves_out_an_unprefixed_vector` |
| `exr-open-layer` | Decode a file with only `diffuse` and `spec` layers. | `diffuse` is the visible bottom layer, `spec` hidden above it. | `pictura-codec::exr_opens_channel_groups_as_layers` |
| `exr-layers-mixed` | Decode a file with a luminance main image and an RGB layer. | RGB document; the luminance layer is neutral. | `pictura-codec::exr_mixes_luminance_and_colour` |
| `exr-open-multipart` | Decode and open a file with a depth part and a colour part with an extra channel. | The colour image opens; the notice names both channels. | `pictura-codec::exr_shows_the_main_image_and_lists_omissions`, `tst_exr::omissionsAreReported` |
| `exr-layers-open` | File > Open the parts file; show a hidden layer; Place the file in an 8-bit document. | The canvas shows the main image, then the shown layer; Place adds one layer with the main image. | `tst_exr::opensLayersAndParts`, `pictura-codec::exr_flat_import_is_the_main_image` |
| `exr-layers-psd` | Write the opened parts file as PSD and read it back. | Same names, positions, visibility and samples. | `pictura-codec::exr_layers_survive_a_psd_save` |
| `exr-layers-save` | File > Save on a two-layer file: cancel Save As, choose the same file and decline, then accept; save without a user. | Save As offers Photoshop; the file changes only when accepted; the save without a user is refused. | `tst_exr::savingLayersOpensSaveAs` |
| `exr-layers-damaged` | Truncate two multi-image files at every byte; flip every byte. | No panic; every truncation is an error. | `pictura-codec::exr_layers_survive_damage` |
| `exr-revert-report` | Revert the two-part file; replace it with a deep file and revert again. | Omissions named, then the reason. | `tst_exr::revertReportsLikeOpen` |
| `exr-refuse-malformed` | Truncate at every byte; corrupt header, table and block-leader bytes and a sample of the pixel data, for every codec. | Errors or a decoded image, never a crash or a huge allocation. | `pictura-codec::exr_refuses_truncated_and_survives_corrupt`, `pictura-codec::exr_survives_corrupt_rle`, `pictura-codec::exr_survives_corrupt_piz`, `pictura-codec::exr_survives_corrupt_b44`, `pictura-codec::exr_survives_corrupt_dwaa` |
| `exr-refuse-budget` | Decode under a small budget and with a giant tile size. | Refused before pixels are read. | `pictura-codec::exr_refuses_over_budget` |
| `exr-refuse-unsupported` | Decode a subsampled colour channel, an odd luminance/chroma window, deep and depth-only files; open all but the odd one. | Refused; the message names the feature. | `pictura-codec::exr_names_unsupported_features`, `tst_exr::refusalNamesTheReason` |
| `exr-layers-unopenable` | Decode files whose other part has a subsampled colour channel, an odd luminance/chroma window or a repeated block; decode under small budgets; decode 20000 layers. | The main image opens; the message names the layers left out and the reason; a colour image left out is not charged for; 8000 layers open. | `pictura-codec::exr_leaves_out_images_it_cannot_open`, `pictura-codec::exr_charges_only_the_images_it_opens`, `pictura-codec::exr_leaves_out_a_damaged_part`, `pictura-codec::exr_caps_the_number_of_layers` |
| `exr-refuse-place` | Place a file with a subsampled colour channel and a deep file. | The summary names each with its reason. | `tst_exr::refusedPlaceNamesTheReason` |
