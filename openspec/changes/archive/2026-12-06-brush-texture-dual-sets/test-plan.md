# Test plan

| Scenario | Steps | Expected | Coverage |
|---|---|---|---|
| Full depth leaves low points unpainted | Paint a hard 40 px stroke over the binary checkerboard (Multiply, Depth 100 %); also check the blend at a 0 and a 1 height. | Dark cells hold alpha 0, light cells 255, the tile repeats. | `pictura-paint::full_depth_leaves_the_patterns_low_points_unpainted`, `pictura-paint::depth_zero_is_a_no_op_and_full_depth_empties_the_low_points` |
| Zero depth is the untextured stroke | Paint the stroke at Depth 0 % and without Texture. | Identical pixels. | `pictura-paint::zero_depth_is_the_untextured_stroke` |
| Each Tip varies the depth per dab | Paint with Each Tip off, on without jitter, and on with Depth Jitter 100 %; evaluate per-dab depths with Minimum Depth and Pen Pressure. | Only the jittered stroke paints a dark cell; depths stay between the minimum and Depth. | `pictura-paint::texture_each_tip_varies_the_depth_per_dab`, `pictura-paint::each_tip_depth_varies_between_minimum_and_depth` |
| Pattern controls reshape the heights | Build tiles with Invert, Scale 200 %, Brightness 150, Contrast −100. | Heights invert, double, rise, flatten to 0.5. | `pictura-paint::invert_scale_and_brightness_reshape_the_heights`, `pictura-paint::the_tile_repeats_in_both_directions` |
| Dual Brush paints only the intersection | Paint a hard 20 px stroke with and without a 6 px, 400 % secondary tip. | A subset; stamps painted, gaps between stamps bare. | `pictura-paint::dual_brush_paints_only_the_intersection`, `pictura-paint::the_mask_paints_only_inside_a_secondary_stamp` |
| The primary jitter is unchanged | Paint a Size Jitter stroke with and without Dual Brush. | The dual stroke is a subset of the plain one. | `pictura-paint::dual_brush_leaves_the_primary_jitter_alone` |
| Secondary stamps follow their own spacing and scatter | Feed the trail a path at 200 % spacing, then with Scatter 200 % and Count 4. | Stamps every 12 px; scattered stamps stay on the path's normal. | `pictura-paint::the_trail_stamps_at_its_own_spacing_and_keeps_two_samples`, `pictura-paint::scatter_spreads_stamps_across_the_path_only_by_default` |
| Noise roughens only the soft edge | Paint a soft stroke with and without Noise; evaluate the transfer at 0, 128, 255. | Strokes differ; empty and full pixels are unchanged. | `pictura-paint::noise_roughens_the_soft_edge_only`, `pictura-paint::noise_edge_moves_soft_coverage_only` |
| Smoothing rounds a corner | Paint a right-angle and a straight three-sample stroke with Smoothing; evaluate the curve. | The corner bows past x = 86; the line stays on its row. | `pictura-paint::smoothing_rounds_the_corner_between_samples`, `pictura-paint::rounds_a_corner`, `pictura-paint::ends_on_the_sample_and_keeps_lines_straight` |
| Locked Texture and Dual Brush survive a preset | Lock both sets with custom values and choose a preset. | Both stay on with their values. | `tst_brush_texture_dual::textureAndDualLocksSurvivePreset` |
| Unlocked Texture and Dual Brush follow a preset | Choose a preset with both sets unlocked. | Both turn off; pattern, scale, depth reset. | `tst_brush_texture_dual::unlockedTextureAndDualFollowPreset` |
| Protect Texture keeps pattern and scale | Turn Protect Texture on and choose a preset. | Texture off and depth reset; pattern and scale kept. | `tst_brush_texture_dual::protectTextureKeepsPatternAndScale` |
| New sets round trip | Change every new value, save, and open a new window. | Every value is restored. | `tst_brush_texture_dual::newSetsRoundTrip` |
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
| The Dual Brush page writes the model | Check Dual Brush; choose Soft Round 45; change Size, Mode, Count, Both Axes. | The model matches; round tips only; no Flip. | `tst_brush_texture_dual::dualPageWritesTheModel` |
| Toggle rows follow the brush | Check four toggle rows, then clear two from the options. | The options and the rows agree. | `tst_brush_texture_dual::toggleRowsFollowThePaintOptions` |
| The sets reach the stroke | Paint the panel preview plain, with Dual Brush, and with Texture. | Each set paints fewer pixels; off restores the plain count. | `tst_brush_texture_dual::setsReachTheStroke` |
