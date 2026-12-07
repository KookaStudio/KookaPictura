# Test plan

| Scenario | Steps | Expected | Coverage |
|---|---|---|---|
| Dual Brush paints only the intersection | Paint a hard 20 px stroke with and without a 6 px, 400 % secondary tip. | A subset; stamps painted, gaps between stamps bare. | `pictura-paint::dual_brush_paints_only_the_intersection`, `pictura-paint::the_mask_paints_only_inside_a_secondary_stamp` |
| The primary jitter is unchanged | Paint a Size Jitter stroke with and without Dual Brush. | The dual stroke is a subset of the plain one. | `pictura-paint::dual_brush_leaves_the_primary_jitter_alone` |
| Secondary stamps follow their own spacing and scatter | Feed the trail a path at 200 % spacing, then with Scatter 200 % and Count 4. | Stamps every 12 px; scattered stamps stay on the path's normal. | `pictura-paint::the_trail_stamps_at_its_own_spacing_and_keeps_two_samples`, `pictura-paint::scatter_spreads_stamps_across_the_path_only_by_default` |
| A sampled secondary tip shapes the stamps | Paint a hard 40 px stroke with a 16 px sampled secondary tip covering only its left half, at wide spacing; also intern the tip twice under one key. | Left of a stamp centre painted, right of it bare; one interned copy. | `pictura-paint::a_sampled_secondary_tip_shapes_the_stamps`, `pictura-paint::interning_keeps_one_copy_per_key` |
| Flip mirrors a sampled secondary tip | Paint the same stroke with Flip on. | Right of a stamp centre painted, left of it bare. | `pictura-paint::flip_mirrors_a_sampled_secondary_tip` |
| Flip leaves a round secondary tip unchanged | Paint a round-tip Dual Brush stroke with and without Flip. | Identical pixels. | `pictura-paint::flip_leaves_a_round_secondary_tip_unchanged` |
| Roundness reaches the brush | Run the existing Brush panel roundness check. | Roundness 30 reaches the controller and the preview paints. | `tst_brush_dynamics::roundnessReachesTheBrush` |
| A flattened tip paints wide | Paint a 20 px, 30 % round dab. | It is wider than it is tall. | `tst_brush_dynamics::flattenedTipPaintsWide` |
| A dynamics row opens its page | Select Shape Dynamics. | Its controls are visible and enabled. | `tst_brush_dynamics::shapeDynamicsPageOpens` |
| A set checkbox writes the model | Clear the Scattering checkbox. | The set disables and keeps its stored values. | `tst_brush_dynamics::setCheckboxWritesTheModel` |
| A padlock retains a set | Lock Color Dynamics and apply a preset. | Color Dynamics is unchanged. | `tst_brush_dynamics::lockedSetSurvivesPreset` |
| Bristle controls write the model | Toggle Bristle Tip, choose Flat Fan, and set the four fields. | The controller reports every value and the preview paints. | `tst_bristle_brushes::bristleControlsWriteTheModel` |
| Bristle disables hardness | Toggle Bristle Tip on. | Hardness and Roundness are disabled; the bristle fields are enabled. | `tst_bristle_brushes::bristleDisablesHardness` |
| Tablet tilt reaches the stroke | Evaluate Pen Tilt and Rotation controls from a tilt/rotation input. | The signals follow the supplied values. | `pictura-paint::tilt_and_rotation_reach_the_signals` |
| Every set row is live | Select each of the six rows. | Enabled, checkable, no "not implemented" text; padlock only on Texture and Dual Brush. | `tst_brush_texture_dual::everySetRowIsLive` |
| The Texture page writes the model | Check Texture; change Pattern, Mode, Invert, Scale, Depth, Contrast. | The model matches; ten modes. | `tst_brush_texture_dual::texturePageWritesTheModel` |
| Each Tip gates the depth variance | Toggle Texture Each Tip. | The three depth-variance controls follow it. | `tst_brush_texture_dual::eachTipGatesTheDepthVariance` |
| The Dual Brush page writes the model | Check Dual Brush; choose Soft Round 45; change Size, Mode, Count, Both Axes, Flip. | The model matches; Use Sample Size disabled. | `tst_brush_texture_dual::dualPageWritesTheModel` |
| Toggle rows follow the brush | Check four toggle rows, then clear two from the options. | The options and the rows agree. | `tst_brush_texture_dual::toggleRowsFollowThePaintOptions` |
| The sets reach the stroke | Paint the panel preview with Dual Brush, then Texture, then neither. | Each paints fewer pixels; off restores the plain preview. | `tst_brush_texture_dual::setsReachTheStroke` |
| A library sampled tip becomes the secondary tip | Import a sampled brush into the library; choose it in the Dual Brush tip list; change Size; click Use Sample Size; choose a round tip. | Bytes and name stored; Size back to the sample size; round tip clears it and disables the button. | `tst_brush_texture_dual::librarySampledTipBecomesSecondary` |
| A sampled secondary tip reaches the stroke | Paint the preview with a round secondary tip, then the sampled one. | The previews differ. | `tst_brush_texture_dual::sampledSecondaryTipReachesThePreview` |
| A removed sampled tip stays listed | Choose the sampled tip, then reset the Brushes library without it. | The tip list still selects it under its name. | `tst_brush_texture_dual::removedSampledTipStaysListed` |

The persistence of Flip and the sampled tip (requirement "Texture and Dual
Brush with presets", unchanged) is covered by extending
`tst_brush_texture_dual::newSetsRoundTrip`.
