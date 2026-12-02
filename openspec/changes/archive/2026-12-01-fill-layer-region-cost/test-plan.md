# Test plan

| Scenario | Steps | Expected | Coverage |
|---|---|---|---|
| `flrc_region_samples` | Composite a 64 × 64 region over a canvas-sized gradient fill and count the generated samples | Exactly 4096 | `pictura-render::gradient_fill_generates_only_the_region_samples` |
| `flrc_exact` | Composite the gradient, pattern, solid, Levels, and Curves documents whole, banded, and over three regions | Every result equals the one-canvas composite | `pictura-render::fill_region_composites_match_the_whole_composite` |
| `flrc_content_box` | Mask a gradient fill to an 80 × 60 box and composite | Inside equals the unmasked composite; outside equals the backdrop | `pictura-render::gradient_fill_blends_only_its_content_box` |
| Interactive response | Open the profile's 4000 × 3000 Gradient Fill PSD in the app; toggle its visibility, change its opacity, and paint a stroke on another layer | The canvas updates promptly and looks the same as before | manual: interactive feel and on-screen appearance need a person at the canvas |
