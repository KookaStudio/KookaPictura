## Design

### Blur payload

The compiled-in `filter.blur.gaussian.blur` step stores both the display
`radius` and the engine `params` array. The action keeps `radius: 2.8` for the
Actions tree row, and sets `params: [8.4]` so the engine's `σ = radius / 3`
mapping produces σ 2.8, matching Photoshop's Radius 2.8 shadow softness.

### Test

The Cast Shadow replay test checks that the shadow below the text is not just
gray but light enough to come from σ 2.8 rather than the sharper σ 0.93, while
the Rust default-action test pins the recorded payload and display field.
