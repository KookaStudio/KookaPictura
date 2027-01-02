# Test plan

| Scenario | Steps | Expected result | Coverage |
| --- | --- | --- | --- |
| `raw_auto_tone` | Apply Auto twice to dark and bright fixtures with edits | Distinct repeatable tone corrections retain WB and other panels | `tst_acr_panels::autoTone` |
| `raw_panel_compare` | Compare one panel, edit another, restore | Only the first panel reverts, including absent keys | `tst_acr_panels::panelCompare` |
| `raw_panel_compare_replace` | Compare, replace settings or edit, compare again | No stale values return | `tst_acr_panels::compareReplacement` |
| `raw_dependent_controls` | Load empty settings, change Detail and Effects strengths and styles | Defaults and dependent fields reflect the active processing | `tst_acr_panels::dependentControls` |
| `raw_parametric_plot` | Move tone and split, restore neutral | Plotted response changes and then returns to diagonal | `tst_acr_panels::parametricPlot` |
| `raw_active_mix` | Toggle and reload grayscale with both mixes populated | Only active controls appear and no edits are lost | `tst_acr_panels::activeMix` |
| `raw_toning_alt` | Hold Alt on hue and balance, release and lose focus | Temporary saturation affects preview only | `tst_acr_panels::inspectToning` |
| `raw_defringe_gap` | Load narrow ranges, type, step and drag both endpoints | No mutation at load, edited gap at least ten | `tst_acr_controls::editHueRanges` |
| `raw_defringe_translate` | Drag both interval interiors to each extreme | Both keys and fields move together at constant width | `tst_acr_panels::translateIntervals` |
| `raw_fractional_radius` | Render edge at two nearby radii | Distinct profiles with identical alpha | `pictura-adjust::raw_fractional_sharpen_radius` |
| `raw_noise_refinements` | Vary each of four refinements with parent off and on | Each responds only with its parent active | `pictura-adjust::raw_noise_refinements` |
| `raw_grain_shape` | Vary small sizes and roughness, repeat | Patterns change independently and reproduce | `pictura-adjust::raw_grain_shape` |
| `raw_vignette_styles` | Compare shapes, three blends and highlight conditions | Distinct geometry and blends with conditional protection | `pictura-adjust::raw_vignette_styles` |
| `raw_wb_modes` | Choose native WB and rendered Auto | Choice availability and values follow source | `tst_acr_panels::sourceBalance` |
| `raw_profile_browser` | Import look, adjust amount, reload and reject invalid | Coefficients and amount persist | `tst_acr_panels::profileImport` |
| `raw_lens_profile` | Load lens and sample fringe | Profile and hue values update | `tst_acr_panels::lensImport` |
| `raw_guided_process` | Analyze tilted edges, provide guides, select PV5 | Geometry and process values update | `tst_acr_panels::guideAndProcess` |
| `raw_global_transport` | Round-trip new global fields | Descriptor, text and XMP retain settings | `pictura-codec::raw_global_transport` |
| `raw_global_processing` | Vary texture, profile, process, optics | Active controls produce deterministic differences | `pictura-adjust::raw_global_processing` |
