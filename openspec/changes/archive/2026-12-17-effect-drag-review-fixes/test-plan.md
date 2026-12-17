# Test plan

| Scenario | Steps | Expected result | Coverage |
| --- | --- | --- | --- |
| `lpr_fx_drag_move` | Unchanged scenario carried by the MODIFIED requirement. | As before. | `pictura-render::move_single_effect_between_layers`, `tst_layers_effect_drag::dragEffectRowMovesEffect` |
| `lpr_fx_drag_copy` | Unchanged. | As before. | `pictura-render::copy_single_effect_keeps_source`, `tst_layers_effect_drag::altDragEffectRowCopiesEffect` |
| `lpr_fx_drag_replace` | A and B both have Outer Glow (size 12 vs 30), B also a Stroke; drag A's Outer Glow onto B. | B has one Outer Glow at size 12 and its single Stroke. | `pictura-render::dragged_effect_replaces_same_type` |
| `lpr_fx_drag_instance` | B has a Drop Shadow; copy A's Drop Shadow onto B twice. Separately move `dropShadow#1` from A onto B. In the panel, Alt-drop A's Stroke onto B three times. | B gains instances after its own (counts 2, then 3); the moved instance closes the gap on A; the panel rows read `Stroke 1`, `Stroke 2`, `Stroke 3` with one history state per drop. | `pictura-render::dragged_repeatable_effect_adds_an_instance`, `pictura-render::dragged_repeat_instance_joins_target_instances`, `tst_layers_effect_drag::copyingAnEffectAgainNumbersTheInstances` |
| `lpr_fx_drag_full` | Give B ten Drop Shadows; check and attempt a drop of A's Drop Shadow. | `can_move_layer_effects` is false; the drop changes nothing. | `pictura-render::a_full_repeatable_type_refuses_another_instance` |
| `lpr_fx_drag_bar` | Unchanged. | As before. | `pictura-render::effects_bar_move_replaces_style_not_blending`, `tst_layers_effect_drag::dragEffectsBarMovesStyle` |
| `lpr_fx_drag_bar_copy` | Unchanged. | As before. | `pictura-render::effects_bar_copy_keeps_source` |
| `lpr_fx_drag_refuse` | Unchanged. | As before. | `pictura-render::effect_drag_refuses_ineligible_targets`, `tst_layers_effect_drag::effectDragRefusesIneligibleRows` |
| `lpr_fx_drag_undo` | Unchanged. | As before. | `tst_layers_effect_drag::effectDragUndoRestoresBoth` |
| `lpr_fx_drag_canvas` | Unchanged. | As before. | `tst_layers_effect_drag::effectDropOnCanvasTargetsTopmostPixels` |
| `lpr_fx_drag_canvas_miss` | Unchanged. | As before. | `tst_layers_effect_drag::effectDropOnCanvasMissChangesNothing` |
| `lpr_fx_drag_same` | Copy one Outer Glow, then the whole bar, onto B twice; hover and drop the second time. | The second hover and drop are both refused, no outline, no history state; a move still applies. | `pictura-render::a_copy_that_changes_nothing_is_refused_on_hover_too`, `tst_layers_effect_drag::copyThatChangesNothingIsRefused` |
| `lpr_fx_drag_outline` | Hover A's Drop Shadow over B's layer, Effects and Outer Glow rows, and over A's own Effects row. | B's layer row is outlined each time; A shows none. | `tst_layers_effect_drag::dropOutlineFramesTheOwningLayer` |
| `lpr_fx_hover` | Unchanged scenario carried by the MODIFIED requirement. | As before. | `tst_layers_effect_drag::effectRowsHighlightOnHover` |
| `lpr_fx_mouse_drag_bar` | Unchanged. | As before. | `tst_layers_effect_drag::mouseDragEffectsRowShowsBanner` |
| `lpr_fx_mouse_drag_row` | Unchanged. | As before. | `tst_layers_effect_drag::mouseDragEffectRowShowsBanner` |
| `lpr_fx_banner_alt` | Start a mouse drag on `1/@fx/dropShadow` and on `1/@fx`; change the drop action to Move, Copy, Move. | The banner window reads Move, Copy, Move with the row's name, and is gone after the drag. | `tst_layers_effect_drag::altSwapsTheBannerText` |
| `lpr_fx_banner_cursor` | Start an effect drag and read its cursors and drag pixmap. | None exceeds 64 by 64 pixels. | `tst_layers_effect_drag::dragCursorStaysHardwareSized` |
