# Test plan

| Scenario | Steps | Expected result | Coverage |
|---|---|---|---|
| healing_controls | Change both tools' controls and switch tools. | Controls retain independent values. | tst_healing_options::controls |
| healing_blend | Repair a textured soft edge with each listed mode on both tools. | Each mode is selectable and uses its blend behavior; Replace preserves edge texture. | pictura-paint::healing_blend_modes, pictura-paint::spot_blend_mode_applies_to_rebuilt_margin |
| healing_source_limit | Request a composite or cross-document source over 4,194,304 pixels. | Visible refusal, no edit or history. | pictura-app::healing_source_limit, tst_healing_options::sourceLimit |
| healing_sample_scope | Heal using three scopes over layers with distinct content. | Source follows scope and only target changes. | tst_healing_options::sampleScopes |
| healing_ignore_adjustments | Sample an adjusted stack with the option on and off. | Adjustment is excluded only when selected. | tst_healing_options::controls, pictura-paint::sampling_scopes_drop_layers_above_and_optionally_adjustments |
| healing_pattern | Select a patterned tile and paint without sampling. | Pattern texture and one undoable history state. | tst_healing_options::patternSource |
| healing_pattern_failure | Paint with a pattern unable to supply texture. | Visible refusal; pixels and history unchanged. | tst_healing_options::patternFailure |
| healing_aligned | Paint successive strokes with Aligned on and off. | Continuous source offset when on; each stroke restarts at the sample point when off. | tst_healing_options::alignedStrokes |
| healing_selection_boundary | Heal beside a high-contrast boundary constrained by a selection. | Outside color does not bleed into the repair. | pictura-paint::healing_selection_boundary |
| healing_spot_layers | Heal an empty target with sampling off and on. | Enabled reads the visible composite; disabled reads only the active layer. | tst_healing_options::spotSampleAll |
| healing_constraints | Heal through a selection on a transparency-locked target. | Outside selection and alpha remain unchanged. | pictura-paint::healing_selection_and_alpha |
| healing_clone_source | Alt-sample and transform the selected Clone Source, then heal. | Transformed source is used and Alt samples. | tst_healing_options::cloneSourcePrecedence, tst_clone_source_overlay::healingTransformedSampling |
| healing_depth | Press each healing tool at 16 and 32 bits. | Visible refusal, no edit or history. | tst_healing_options::unsupportedDepth |
| healing_channels | Heal 8-bit RGB, grayscale, CMYK, Lab and multichannel fixtures. | Native planes remain intact and repaired. | pictura-paint::healing_native_channels |
| healing_native_refusal | Use a native non-RGB document with composite sampling and a non-Normal blend mode. | Both visibly refuse without pixel or history changes. | tst_healing_options::unsupportedNativeOptions, pictura-paint::healing_refuses_normalized_native_and_retained_native_layers |
| healing_cross_document_lifetime | Sample a same-mode source in another document, heal, then close the source and try again. | First stroke uses the source; the next visibly refuses without an edit. | tst_healing_options::sourceLifetime, tst_healing_options::replacedSourceRefuses |
| healing_cross_document | Sample from grayscale and incompatible different-mode documents. | Both different-mode sources are visibly refused without changing pixels or history; higher-depth sources are refused. | tst_healing_options::sourceCompatibility, tst_healing_options::deeperSourceRefuses, pictura-app::healing_source_depth |
| Sample then paint | Paint before and after Alt-sampling in Sampled mode. | First attempt refuses; second adds one history state. | tst_healing_options::sampleThenPaint |
