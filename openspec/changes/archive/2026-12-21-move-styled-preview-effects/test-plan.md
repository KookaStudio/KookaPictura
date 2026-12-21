# Test plan

| Scenario | Steps | Expected | Coverage |
|---|---|---|---|
| `lct_move_preview_effects` | Build the single-layer Move image of a styled pixel layer with an outside 6 px stroke, and drag the layer in the GUI walkthrough | The moving image includes the stroke outside the content, and the preview keeps it during the drag | `pictura-app::a_styled_layer_move_image_includes_its_effect_pad` |
