# Test Plan

## imaging/liquify-filter

| Scenario | Steps | Expected | Coverage |
|---|---|---|---|
| `lq_backdrop_blend` | Duplicate a striped layer, open Liquify in Advanced mode, turn on Show Backdrop, choose Blend, set Opacity to 100, then 50. | Each stripe shows its colour multiplied by itself, then the midpoint between the colour and that product; never black. | `tst_liquify_dialog::blendBackdropMultipliesTheLayer` |
