# Test plan

| Scenario | Steps | Expected result | Coverage |
| --- | --- | --- | --- |
| `hue_colorize_absolute` | Apply Colorize to colored patches with relative edits present. | Hue and saturation are absolute, lightness is preserved, relative edits are ignored. | `pictura-adjust::hue_saturation_colorize_absolute_and_ignores_ranges` |
| `hue_colorize_red` | Apply Colorize with hue 0 and positive saturation. | Red dominates and lightness is preserved. | `pictura-adjust::hue_saturation_colorize_red_at_zero_hue` |
| `hue_colorize_psd` | Encode and decode hue2 with Colorize and a custom range band. | Colorize values, ranges, and band degrees round-trip; legacy flag with zero triple reads off. | `pictura-codec::hue_saturation_colorize_round_trips`; `pictura-codec::source_free_hue_saturation_preserves_colorize_and_moved_band` |
| `hue_band_psd` | Set a valid and an invalid range band through the codec helper. | Valid band round-trips; malformed geometry is refused. | `pictura-codec::hue_saturation_band_round_trips` |
| `hue_band_weight` | Evaluate the Reds default band at 0, 350, 330, 30, and 120 degrees. | Weights are 1, 1, 0.5, 0.5, and 0. | `pictura-adjust::a_band_wraps_through_zero_and_ramps_linearly` |
| `hue_band_edit` | Read and set bands through the renderer helper, then try an invalid band. | Valid edit is stored and readable; invalid edit is refused. | `pictura-render::hue_saturation_band_edits_and_validates` |
| `hue_colorize_dialog` | Toggle Colorize in the dialog, edit saturation, preview, cancel, then apply. | Preview colorizes, Cancel restores, OK records one history state. | `tst_hue_saturation_controls::colorizePreviewsAndApplies` |
| `hue_colorize_foreground` | Enable Colorize with chromatic and with black/white foreground. | Hue follows the chromatic foreground, otherwise 0 degrees. | `tst_hue_saturation_controls::colorizeSeedsForegroundHue` |
| `hue_colorize_panel` | Toggle Colorize in Properties, edit, commit, then Reset. | Colorize controls appear, canvas changes, Reset restores neutral Colorize off. | `tst_hue_saturation_controls::propertiesColorizeToggleAndReset` |
| `hue_band_bar` | Drag outer, inner, centre, and Ctrl-drag on the range bar. | Stored band degrees update per the drag semantics and preview updates. | `tst_hue_saturation_controls::rangeBarEditsBand`; `tst_hue_saturation_controls::rangeBarOuterHandleCollapsesWithoutWrap` |
| `hue_band_names` | Move the Yellows band into the red region. | Menu shows Reds and Reds 2. | `tst_hue_saturation_controls::rangeBarRenamesMovedRange` |
| `hue_eyedroppers` | Sample with each eyedropper mode and with Shift/Alt. | Selected range recenters, expands, or shrinks. | `tst_hue_saturation_controls::eyedroppersSetAddAndSubtract` |
| `hue_on_image_sat` | Drag horizontally over a chromatic pixel with the on-image tool. | Sampled range saturation changes. | `tst_hue_saturation_controls::onImageDragsSaturation` |
| `hue_on_image_hue` | Ctrl-drag horizontally over a chromatic pixel with the on-image tool. | Sampled range hue changes. | `tst_hue_saturation_controls::onImageCtrlDragsHue` |
| `hue_colorize_presets` | Choose Sepia, Cyanotype, and a master-only preset in the dialog. | Colorize presets enable absolute colorize; master preset clears it and ranges. | `tst_hue_saturation_controls::colorizePresetsApply` |
