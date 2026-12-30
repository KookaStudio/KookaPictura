| Scenario | Steps | Expected result | Coverage |
| --- | --- | --- | --- |
| scale-patterns | Apply 50% Scale Effects to positioned overlay and bevel patterns, then disable them and repeat. | Tile scale and both signed axes halve only while enabled. Depth and link survive. | `pictura-render::scale_effects_scales_pixel_sizes_but_not_percentages`, `pictura-render::scaling_positioned_patterns_respects_disabled_effects` |
| resize-patterns | Halve the document with Scale Styles after disabling the overlay and texture. | Scale and phase halve again while the patterns remain off. | `pictura-render::scaling_positioned_patterns_respects_disabled_effects` |
