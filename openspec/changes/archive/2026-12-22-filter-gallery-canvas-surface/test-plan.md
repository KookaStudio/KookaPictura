# Test Plan

| Scenario | Steps | Expected result | Coverage |
| --- | --- | --- | --- |
| `fg_preview_canvas` | Apply Business Class, open the Filter Gallery dialog, inspect the preview viewport palette and grab the viewport's top-left corner. | The viewport background role resolves to `surface-canvas` (`#1f2125`) and the rendered corner pixel is dark gray, not the yellow border. | `tst_filter_gallery::previewCanvasUsesDarkGrayBackground` |
