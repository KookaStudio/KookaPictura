| Scenario | Steps | Expected result | Coverage |
| --- | --- | --- | --- |
| `raw_pair_fit` | Cycle comparison on two patterned images | Entire centred images appear vertically then horizontally, followed by single view | `tst_acr_preview::pairedFit` |
| `raw_pair_navigation` | Zoom from corresponding points in each pane and middle-drag, including after cropping one image | Both images preserve the anchor and move together while smaller crops stay visible | `tst_acr_preview::pairedNavigation` |
| `raw_zoom_popup` | Open the popup, inspect groups, choose a preset, drag in small increments with the toggle on and off and fit | Presets, grouping, anchored zoom gestures and Fit work | `tst_acr_preview::zoomPopup` |
