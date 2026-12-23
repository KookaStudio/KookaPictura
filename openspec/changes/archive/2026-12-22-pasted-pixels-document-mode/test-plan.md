# Test Plan

| Scenario | Steps | Expected result | Coverage |
| --- | --- | --- | --- |
| `ppm_gray_luma` | Paste an opaque pure-red 2×2 clip into a Grayscale document. | Planes `0`, `-1`; plane `0` reads 76; the composite shows gray 76. | `pictura-render::pasted_colour_in_grayscale_is_luma` |
| `ppm_gray_roundtrip` | Copy the Grayscale layer and paste it into the same document. | Planes `0`, `-1`; the gray plane equals the source's. | `pictura-render::grayscale_copy_and_paste_keeps_its_values` |
| `ppm_gray_into` | Paste Into a pure-red clip over a one-pixel selection in a Grayscale document. | Planes `0`, `-1`; plane `0` reads 76; the mask is the selection. | `pictura-render::paste_into_grayscale_keeps_the_selection_mask` |
| `ppm_rgb_unchanged` | Paste `[10, 20, 30, 40]` pixels into an RGB document. | Planes `0`, `1`, `2`, `-1` read 10, 20, 30, 40. | `pictura-render::pasted_colour_in_rgb_keeps_rgb_planes` |
