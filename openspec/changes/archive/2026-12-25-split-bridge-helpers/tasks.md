## 1. Regression checks

- [x] 1.1 Add planar_alpha_conversions_preserve_sampling and numeric_layer_paths_keep_legacy_ordering.

## 2. Split the helpers

- [x] 2.1 Export the renderer path parser and share numeric parsing across bridge callers.
- [x] 2.2 Move planar conversion and sampling to the renderer.
- [x] 2.3 Separate layer_codec, geometry, image_view and hit_testing and update callers to explicit imports.
