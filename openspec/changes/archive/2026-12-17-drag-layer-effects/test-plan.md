# Test plan

| Scenario | Steps | Expected result | Coverage |
| --- | --- | --- | --- |
| `lpr_fx_drag_move` | A has Drop Shadow + Stroke; drag `A/@fx/dropShadow` onto B's row without modifiers. | B has A's Drop Shadow; A keeps only Stroke; history grew by one. | `pictura-render::move_single_effect_between_layers`, `tst_layers_effect_drag::dragEffectRowMovesEffect` |
| `lpr_fx_drag_copy` | Same setup; drop with `Alt`. | B has the Drop Shadow; A unchanged. | `pictura-render::copy_single_effect_keeps_source`, `tst_layers_effect_drag::altDragEffectRowCopiesEffect` |
| `lpr_fx_drag_replace` | A and B both have Drop Shadow (distance 5 vs 20) and B has Stroke; drag A's Drop Shadow onto B. Also drag `dropShadow#1` from a layer with two instances. | B has one Drop Shadow at distance 5 and its Stroke; a repeat instance replaces B's first instance and closes the gap on the source. | `pictura-render::dragged_effect_replaces_same_type`, `pictura-render::dragged_repeat_instance_replaces_first` |
| `lpr_fx_drag_bar` | A: Drop Shadow + Stroke; B: Outer Glow, fill 50%; drag `A/@fx` onto B. | B has exactly Drop Shadow + Stroke, fill 50%; A has no effect block. | `pictura-render::effects_bar_move_replaces_style_not_blending`, `tst_layers_effect_drag::dragEffectsBarMovesStyle` |
| `lpr_fx_drag_bar_copy` | Same; drop with `Alt`. | B has A's effects; A unchanged. | `pictura-render::effects_bar_copy_keeps_source` |
| `lpr_fx_drag_refuse` | Drop an effect on the Background, a group, a Lock All layer, and A's own `/@fx` row. | Each drop is refused, document and history unchanged. | `pictura-render::effect_drag_refuses_ineligible_targets`, `tst_layers_effect_drag::effectDragRefusesIneligibleRows` |
| `lpr_fx_drag_undo` | Move A's Drop Shadow to B, then undo. | A has Drop Shadow again; B as before. | `tst_layers_effect_drag::effectDragUndoRestoresBoth` |
| `lpr_fx_drag_canvas` | B above A, B opaque at (10,10); drop A's Drop Shadow on the canvas at (10,10). | B has the Drop Shadow; A doesn't; one history state. | `tst_layers_effect_drag::effectDropOnCanvasTargetsTopmostPixels` |
| `lpr_fx_drag_canvas_miss` | Drop on a fully transparent point, and on a point where A is topmost. | Document and history unchanged. | `tst_layers_effect_drag::effectDropOnCanvasMissChangesNothing` |
| `lpr_synthetic_drag` | Start a drag on `1/@fx`, `1/@fx/dropShadow`, a layer row, and a Smart Filters header. | The Effects header and effect row carry their own paths, the layer row its path, the Smart Filters header nothing. | `tst_layers_effects::effectRowsDragThemselves`, `tst_layers_smart_filters::filterRowStillDrags` |
| `lpr_one_list_toggle` | Unchanged scenario carried by the MODIFIED requirement. | As before. | `tst_layers_smart_filters::oneToggleControlsBothLists` |
| `lpr_fx_list_toggle` | Unchanged. | As before. | `tst_layers_effects::effectsListToggleSitsOnTheLayerRow` |
| `lpr_sf_list_toggle` | Unchanged. | As before. | `tst_layers_smart_filters::smartFiltersListToggleSitsOnTheLayerRow` |
| `lpr_list_closed` | Unchanged. | As before. | `tst_layers_effects::closingTheListHidesTheGroup`, `tst_layers_smart_filters::closingTheListHidesTheGroup` |
| `lpr_nested_cell` | Unchanged. | As before. | `tst_layers_effects::nestedRowsFormOneCell`, `tst_layers_smart_filters::nestedRowsFormOneCell` |
| `lpr_synthetic_no_thumb` | Unchanged. | As before. | `tst_layers_effects::syntheticRowsHaveNoThumbnail` |
| `lpr_nested_eye` | Unchanged. | As before. | `tst_layers_effects::nestedEyeAlignsWithImageThumb` |
| `lpr_nested_hidden` | Unchanged. | As before. | `tst_layers_effects::hiddenEffectShowsFadedEye` |
| `lpr_synthetic_click` | Unchanged. | As before. | `tst_layers_effects::clickingEffectRowSelectsLayer` |
| `lpr_group_chevron_kept` | Unchanged. | As before. | `tst_layers_effects::groupKeepsNestedLayersChevron` |
| Drag gesture feel | Real mouse drag of an effect row: cursor shows move vs copy as `Alt` toggles, whole target row highlights. | Highlight and cursor match the drop outcome. | manual: native drag cursor and live highlight are not observable offscreen |
