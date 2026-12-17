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
