# Test plan

The listed automated cases were written but not run in this session. There are no manual rows.

| Scenario | Steps | Expected result | Coverage |
|---|---|---|---|
| mx_load_solid | Alt-click a two-colour composite with solid enabled; dry paint through the app. | Uniform load. | `pictura-paint::sampled_solid_load`, `tst_mixer_brush::sampledSolid` |
| mx_load_texture | Repeat the Alt-click and dry paint with solid disabled. | Colour variation survives. | `pictura-paint::sampled_varying_load`, `tst_mixer_brush::sampledVarying` |
| mx_load_controls | Toggle option; replace sample with foreground, Load and Clean. | Option follows state; replacements clear variation. | `tst_mixer_brush::loadControls` |
| mx_load_sample_all | Drag from one colour to another and back on an empty layer, first with all-layer pickup on and then off. The path grows left and up and crosses the sample cache. | Only on picks up lower layer; active layer receives paint. | `tst_mixer_brush::sampleAllLayers` |
| mx_load_edges | Alt-click a partly transparent composite at a document edge with Sample All Layers on and off, then an entirely transparent area. | Both settings use the composite; alpha weighting is correct, out-of-document pixels are transparent, and empty sampling retains load. | `tst_mixer_brush::loadEdges` |
| mx_load_carry | Sample composite and paint consecutive dry strokes without replacement. | Variation survives and sampling makes no history state. | `tst_mixer_brush::loadCarry` |
| mx_load_bounded | Use a large varying load and a large wet uniform bristle tip. | Carried grids are bounded and retain variation. | `pictura-paint::sampled_load_work_is_bounded`, `pictura-paint::wet_uniform_bristle_load_carries_variation` |
| mx_shortcuts | Send digit, Shift+digit and Alt+Shift+digit with Mixer active. | Wet, Flow and Mix controls change respectively. | `tst_mixer_brush::numericShortcuts` |
| mx_zero | Send quick unmodified 00 after setting Wet and Mix. | Both become zero. | `tst_mixer_brush::zeroReset` |
| mx_shortcut_collision | Use all Mixer digit modifiers and quick 00 on canvas; wait for pending layer shortcut commits, then use layer shortcuts in layer scope. | No layer opacity, fill or history changes for Mixer; layer shortcuts still work. | `tst_mixer_brush::shortcutCollision` |
| mx_shortcut_scope | Type in a field and use another tool. | Input is not intercepted by Mixer. | `tst_mixer_brush::shortcutScope` |
| mx_preset_order | Stroke across a colour boundary with each preset. | Wetness ordering holds. | `pictura-paint::preset_strokes_hold_their_documented_ordering` |
| A wet bristle stroke varies across the tip | Paint a wet bristle stroke across a boundary. | Cross-section varies. | `pictura-paint::wet_bristle_stroke_varies_across_the_tip` |
| A dry bristle stroke stays crisp | Paint a dry bristle stroke across a boundary. | Loaded colour remains crisp. | `pictura-paint::dry_bristle_stroke_stays_crisp` |
| mx_bristle_load | Paint consecutive strokes with a varying load, then paint with a solid load. | Variation survives both varying-load strokes; the solid load is uniform. | `pictura-paint::bristle_sampled_load` |
