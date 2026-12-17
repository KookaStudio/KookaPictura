# Test plan

| Scenario | Steps | Expected result | Coverage |
| --- | --- | --- | --- |
| `lpr_fx_hover` | Unchanged scenario carried by the MODIFIED requirement. | As before. | `tst_layers_effect_drag::effectRowsHighlightOnHover` |
| `lpr_fx_mouse_drag_bar` | Unchanged. | As before. | `tst_layers_effect_drag::mouseDragEffectsRowShowsBanner` |
| `lpr_fx_mouse_drag_row` | Unchanged. | As before. | `tst_layers_effect_drag::mouseDragEffectRowShowsBanner` |
| `lpr_fx_banner_alt` | Start a mouse drag on `1/@fx/dropShadow` and on `1/@fx`; change the drop action to Move, Copy, Move (per-action cursors were superseded by the banner window of `effect-drag-banner-window`). | The banner window reads `Move Drop Shadow` / `Copy Drop Shadow` and `Move Effects` / `Copy Effects`. | `tst_layers_effect_drag::altSwapsTheBannerText` |
| Live switch on screen | On X11, drag an effect over another layer, then press and release `Alt` while moving. | The banner reads `Copy …` while `Alt` is held and `Move …` after release. | manual: the platform drag cursor is not observable offscreen |
