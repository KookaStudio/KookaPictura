# Test plan

| Scenario | Steps | Expected | Coverage |
|---|---|---|---|
| `bp_light_stroke_ink` | Apply the dark family, build a main window with the Brush panel, then apply the light family and process events. | The panel stroke preview's most opaque pixel is light ink under the dark family and dark ink (lightness < 96) under the light family. | `tst_brush_dynamics::brushTipPreviewsFollowLightFamily` |
| `bpp_light_tip_ink` | With the dark family applied, read the options-bar tip button, the static picker tip, and the live picker grid's first thumbnail and its bottom label band; then apply the light family and read them again. | Each tip preview is light ink under the dark family and dark ink (lightness < 96) under the light family, and the grid label is dark content ink under the light family. | `tst_brush_dynamics::brushTipPreviewsFollowLightFamily` |
| `bpp_dark_tip_ink` | Same fixture as `bpp_light_tip_ink`, reading the dark-family values. | The tip button, picker tip, grid thumbnail, and grid label paint in light ink (lightness > 200). | `tst_brush_dynamics::brushTipPreviewsFollowLightFamily` |
