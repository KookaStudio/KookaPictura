# Test Plan

| Scenario | Steps | Expected result | Coverage |
| --- | --- | --- | --- |
| `prm_gray_luma` | Place an opaque pure-red 2×2 raster into a Grayscale document. | Planes `0`, `-1`; plane `0` reads 76; the composite shows gray 76. | `pictura-render::placed_colour_in_grayscale_is_luma` |
| `prm_gray_neutral` | Place the neutral values 0, 1, 128, 255 into a Grayscale document. | The gray plane reads 0, 1, 128, 255. | `pictura-render::placed_gray_values_survive_grayscale` |
| `prm_rgb_unchanged` | Place `[10, 20, 30, 40]` pixels into an RGB document. | Planes `0`, `1`, `2`, `-1` read 10, 20, 30, 40. | `pictura-render::placed_colour_in_rgb_keeps_rgb_planes` |
| `prm_gray_smart_object` | Author the Place payload of a pure-red raster for Grayscale and read it. | The embedded document is Grayscale; its layer and composite read 76. | `pictura-render::grayscale_smart_object_payload_embeds_luma` |
| `prm_gray_save` | Place pure red into a Grayscale document, save, reopen. | It reopens Grayscale; the placed gray plane reads 76. | `pictura-render::placed_colour_in_grayscale_saves_luma` |
| `prm_cmyk_save` | Place pure red into a CMYK document; save and reopen. | The composite shows red; it reopens CMYK; the placed plates decode to red. | `pictura-render::placed_colour_in_cmyk_encodes_on_save` |
| `prm_lab_save` | Place pure red into a Lab document; save and reopen. | The composite shows red; it reopens Lab; the placed plates decode to red. | `pictura-render::placed_colour_in_lab_encodes_on_save` |
