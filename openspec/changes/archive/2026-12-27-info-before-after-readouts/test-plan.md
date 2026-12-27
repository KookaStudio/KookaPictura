# Test Plan

`tst_info_before_after` drives the real dialogs, the Properties panel, and the
canvas of a full main window and reads the Info panel.

| Scenario | Steps | Expected | Coverage |
| --- | --- | --- | --- |
| `iba_dialog` | Open a flat grey picture, place a sampler, hover, open Brightness/Contrast, and raise Brightness. | Pointer and sampler read `100/n`, where `n` is the previewed composite. | `tst_info_before_after::dialogPairsPointerAndSamplers`, `pictura-app::adjustment_readout_pairs_a_pixel_layer`, `pictura-app::adjustment_readout_pairs_a_mask_target` |
| `iba_modes` | Preview an adjustment; switch the readout to Grayscale, 16-bit, and Opacity. | Pairs in Grayscale and at 16 bits; one value for Opacity. | `tst_info_before_after::pairsFollowModeAndDepth` |
| `iba_section` | Preview Variations over the left half with a sampler on the right half; then apply it whole. | The sampler's pair equals the untouched and the applied pixel. | `tst_info_before_after::samplerOutsideTheSectionIsAdjusted`, `pictura-app::adjustment_readout_adjusts_outside_the_section` |
| `iba_filter` | Preview Gaussian Blur over a two-colour picture. | Single values. | `tst_info_before_after::filterPreviewStaysSingle` |
| `iba_properties` | Move a Brightness/Contrast layer's slider in Properties, then commit. | `before/after` during the edit, the new single value after it. | `tst_info_before_after::propertiesEditPairsUntilCommit` |
| `iba_pause` | Drag Brightness in Properties, hold still for over a second, then release. | The pair and history stay put while held; the release gives single values and one state. | `tst_info_before_after::pausedDragKeepsThePairs`, `tst_info_before_after::heldButtonElsewhereDoesNotDelayTheCommit` |
| `iba_exact` | Solo an adjustment layer's mask and move Brightness twice with a standalone Info panel bound. | Both readouts pair after each step and read single values after the commit. | `tst_info_before_after::soloedMaskEditPairs` |
| `iba_escape` | Move the slider, then press Esc in the panel. | The single value from before the edit. | `tst_info_before_after::escapeRevertsTheProperties` |
| `iba_cancel` | Turn Preview off, on, then cancel the dialog. | Single, paired, then the original single values. | `tst_info_before_after::previewOffAndCancelRevert` |
| `iba_hover` | With a dialog open through the modal runner, move the pointer over the canvas. | The Info panel follows; the canvas emits no pointer move. | `tst_info_before_after::hoverReachesTheInfoPanelDuringADialog` |
| Readability | Open Curves on a photograph with four samplers and the panel at its default width, light and dark themes. | Paired values are readable and not clipped. | manual: legibility on a real display is a visual judgement |
