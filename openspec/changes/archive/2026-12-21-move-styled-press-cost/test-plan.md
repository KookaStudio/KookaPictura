# Test plan

| Scenario | Steps | Expected | Coverage |
|---|---|---|---|
| `mvp_cpu_budget` | Run `move_gesture_profile` with `PICTURA_PROFILE_SIDE=4000` in release; on a real display drag a 4000×4000 document with GPU compute off, one layer, a link set, a styled layer, at fit and 100 % | One-layer, group, styled-at-fit and styled-at-100% presses and the release at 50 ms or less; no visible stall (the #1932–#1933 cases are excluded) | manual: wall-clock budgets depend on the machine, so CI asserts no timing; `pictura-app::move_gesture_profile` is the `#[ignore]`d measurement, and the stroke build behavior is covered by `pictura-render::stroke_on_an_opaque_canvas_builds_no_pass`, `pictura-render::stroke_band_is_bounded_to_its_content_support`, and `pictura-app::an_opaque_styled_layer_previews_at_level_zero` |
