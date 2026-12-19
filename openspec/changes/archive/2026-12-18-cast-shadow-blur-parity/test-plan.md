# Cast Shadow blur parity test plan

| Scenario | Steps | Expected result | Coverage |
|---|---|---|---|
| `ae_default_cast_shadow_play` | Play Cast Shadow (type) on a document with a type layer | The rasterized original sits below a Multiply 75% "Shadow" layer whose gray flipped shadow is softly blurred (σ 2.8), and playback finishes without error | `tst_actions_cast_shadow::castShadowReplays`, `pictura-script::ae_cast_shadow_default_steps` |
