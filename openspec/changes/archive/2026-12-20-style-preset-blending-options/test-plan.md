# Test plan

Codec, render and app-bridge behavior is covered by Rust tests. Panel, drag and
dialog behavior is covered by `tst_styles_panel` and `tst_layer_style`, which
drive a real main window offscreen. Photoshop CS6 interoperability remains
manual.

| Scenario | Steps | Expected result | Coverage |
| --- | --- | --- | --- |
| `asl_blend_options_round_trip` | Build an `.asl` record with `Lefx` and a `blendOptions` object carrying mode, opacity, fill, knockout, Blend If, channel restrictions and an unknown key; decode and re-encode. | Both descriptors decode; unknown key survives; re-encoded bytes decode to the same payload. | `pictura-codec::asl_blend_options_round_trip` |
| `asl_blend_options_only` | Decode an `.asl` record whose `Styl` has `blendOptions` but no `Lefx`. | Payload has no effects and the same `blendOptions`. | `pictura-codec::asl_blend_options_only` |
| `native_style_blend_round_trip` | Encode and decode a native style with effects and `blendOptions`; decode a legacy effects-only native style. | New payload round-trips both descriptors; legacy payload yields effects only. | `pictura-codec::native_style_blend_round_trip` |
| `lsa_clear_blend_options` | Set Multiply, 50% opacity, 25% fill, Deep knockout, Blend Interior, a Blend If range and a restricted channel; call `clear_layer_style` twice. | Effects gone, every Blending Options field default, second clear returns 0. | `pictura-render::clear_resets_blending_options` |
| `sty_apply_blending_options` | Select a stroked layer and click a preset carrying Drop Shadow and Multiply/50% with Blend If and channel restriction. | Effects and Blending Options replaced; one "Apply Style" state. | `tst_styles_panel::applyAppliesBlendingOptions`, `pictura-app::style_apply_replaces_blending_options` |
| `sty_drag_blending_options` | Drop a preset carrying Blending Options on a pixel layer's row. | Layer takes the preset's effects and Blending Options. | `tst_styles_panel::dropOnLayersRowApplies`, `pictura-app::style_apply_replaces_blending_options` |
| `sty_apply_blending_append` | Layer at 40% opacity with a Stroke Shift-clicks a preset carrying Drop Shadow and Blending Options. | Both effects present; opacity and other blending stay. | `tst_styles_panel::shiftClickAppends`, `pictura-app::style_append_keeps_blending_options` |
| `sty_apply_effects_only` | Layer at Multiply/50% clicks a preset with effects and no `blendOptions`. | Effects replaced; Multiply/50% kept. | `pictura-app::style_apply_effects_only_keeps_blending` |
| `sty_new_style_dialog` | Open New Style on a styled layer; check defaults; clear name; uncheck both boxes. | Both boxes checked by default; OK unavailable for empty name or neither box checked. | `tst_styles_panel::newStyleDialogDefaultsAndValidation` |
| `sty_create_blending_only` | New Style with Include Layer Effects unchecked, name "Blend Only"; apply to another layer; save/load `.asl`. | Style saved, target gets Blending Options and loses effects, `.asl` round-trips. | `tst_styles_panel::createBlendingOnlyStyle`, `pictura-app::style_blending_only_round_trips` |
| `sty_create_effects_only` | New Style with Include Layer Blending Options unchecked; apply to another layer. | Target gets effects, keeps its own Blending Options. | `tst_styles_panel::createEffectsOnlyStyle`, `pictura-app::author_preset_respects_include_flags` |
| `sty_create_blend_only_enabled` | Activate a layer with no effects but custom Blending Options; open New Style. | Create New Style enabled; Include Layer Effects unchecked and disabled; style can be created. | `tst_styles_panel::createNeedsAStyledLayer`, `pictura-app::author_preset_respects_include_flags` |
| `sty_clear_blending_options` | Click Clear Style on a layer with effects and custom Blending Options. | No effects, Blending Options at defaults, one history state. | `tst_styles_panel::clearStyleRemovesEffects`, `pictura-render::clear_resets_blending_options` |
| `style_new_style_dialog` | Open New Style from Layer Style dialog; uncheck Include Layer Blending Options; save; apply to another layer. | Saved style has effects only and leaves target Blending Options unchanged. | `tst_layer_style::newStyleDialogCheckboxes`, `pictura-app::author_preset_respects_include_flags` |
| `style_preset_blend_options` | Apply a Drop Shadow + Multiply/50% preset from the Styles page, accept; repeat with Cancel. | Staged layer gets both; OK records one state; Cancel restores effects and Blending Options. | `tst_layer_style::stylePresetAppliesBlendingOptions` |
| `asl_blend_options_photoshop` | Save a style with Blending Options as `.asl` and open it in Photoshop CS6. | CS6 shows the same effects and Blending Options. | manual: needs Photoshop CS6, which is not available to automation |
