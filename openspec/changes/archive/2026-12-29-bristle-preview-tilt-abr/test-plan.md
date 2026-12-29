# Test plan

| Scenario | Steps | Expected | Coverage |
|---|---|---|---|
| `preset_codec_bristle` | Decode percent and fraction tips; round-trip a native set. | Equal settings; equal library. | `pictura-codec::abr_bristle_presets_decode` |
| `preset_codec_bristle_clamp` | Decode oversized values. | Range maxima. | `pictura-codec::abr_bristle_values_clamp` |
| `preset_codec_bristle_partial` | Decode four problem tips. | One import, four named reports. | `pictura-codec::abr_bristle_problems_are_reported` |
| `preset_codec_bristle_cs6` | Save bristle brushes of each shape from CS6, import them, and compare the settings. | Shapes and values match. | manual: needs a file saved by Photoshop CS6, and Adobe-generated samples stay out of the repository |
| A smooth tip is unchanged | Paint the same stroke with the default config before and after the bristle field exists. | Pixels are identical. | `pictura-paint::smooth_tip_is_unchanged` |
| Zero bristles still paint | Paint one dab with a bristle tip at Bristles 0. | At least one pixel changes. | `pictura-paint::zero_bristles_still_paint` |
| Flat and round marks differ | Build a Flat and a Round dab at the same size and count; measure a cross-section. | The Flat section is wider and flatter than the Round one. | `pictura-paint::flat_and_round_marks_differ` |
| Bristles changes the streak count | Build dabs at Bristles 10 and 90. | The high value has more tracks. | `pictura-paint::bristles_changes_the_streak_count` |
| Length and thickness change the mark | Compare the reach and half-width of two tips with different Length/Thickness. | Higher Length reaches farther; higher Thickness is wider. | `pictura-paint::length_and_thickness_change_the_mark` |
| `brs_ten_shapes` | Build one dab per shape; map codes 0-9. | All tracks differ; ten shapes map. | `pictura-paint::every_shape_has_its_own_root_line`, `pictura-paint::abr_codes_map_every_shape_once` |
| `brs_tilt_projects` | Paint one dab upright, then tilted right, down, and up. | Each mark reaches farther toward its tilt. | `pictura-paint::projected_tilt_lengthens_and_turns_the_fan` |
| `brs_tilt_needs_projection` | Paint tilted with projection off and upright with it on. | Pixels are identical. | `pictura-paint::tilt_needs_brush_projection` |
| `brs_tilt_scale` | Set Tilt Scale 0 and tilt. | Pixels match the upright dab. | `pictura-paint::tilt_scale_zero_keeps_the_fan` |
| `brs_tilt_bounds` | Lean every shape at Length 500 %. | Every track ends inside the reach. | `pictura-paint::leaned_tracks_stay_inside_the_reach` |
| `brs_tilt_mixer` | Paint a Mixer dab upright and tilted down. | The tilted mark reaches farther down. | `pictura-paint::projected_tilt_leans_a_bristle_mixer_dab` |
| `brs_head_turns` | View a flat head at yaw 0, 90, 360. | Narrow at 90; 360 matches 0. | `pictura-paint::preview_turns_with_the_view` |
| `brs_head_fits` | Turn every shape at three lengths. | No point leaves the unit circle. | `pictura-paint::preview_fits_at_every_rotation` |
| `brs_head_settings` | Change each input. | The strands change. | `pictura-paint::preview_follows_the_settings` |
| Brush Presets opens the picker | Click Brush Presets in the Brush panel. | The picker opens. | `tst_extended_brush_tips::brushPresetsButtonOpensPicker` |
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
| `bp_bristle_shapes` | Read the list and choose every entry. | Photoshop order; ten stored values. | `tst_bristle_brushes::shapesListInPhotoshopOrder` |
| `bp_preview_toggle` | Turn Bristle Tip on and off. | The preview shows and hides. | `tst_bristle_brushes::previewShowsOnlyForBristles` |
| `bp_preview_turns` | Drag, double-click, press arrows and Home. | The view turns, clamps, and resets. | `tst_bristle_brushes::previewTurnsWithDragAndKeys` |
| `bp_preview_settings` | Change shape, length, angle, and pose tilt. | The drawing follows; tilt needs projection. | `tst_bristle_brushes::previewFollowsTheSettings` |
| `bpp_imported_bristle` | Import a generated `.abr` and choose its brush. | The bristle controls hold the file values. | `tst_bristle_brushes::importedBristlePresetApplies` |
