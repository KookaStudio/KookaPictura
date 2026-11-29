# Test plan

All `tst_navigator_panel` cases drive a standalone `NavigatorPanel` bound to a shown
`ImageView` holding a 400×300 image, offscreen, under a scoped state home. The
exception is `panelMenuOpensOptions`, which uses the main window so that the
registered panel-menu hook runs.

| Scenario | Steps | Expected result | Coverage |
| --- | --- | --- | --- |
| nav_slider_zoom | Set the Navigator slider to a new position. | The canvas zoom equals the slider's mapped zoom. | `tst_navigator_panel::sliderSetsZoom` |
| lnav_slider_track | Press the jump slider's groove and drag without releasing. | The value jumps to the press and tracks the drag. | `tst_shared_widgets::jumpSliderJumpsToClickAndTracks` |
| nav_typed_zoom | Type 250 and press Enter; type 5000; type 0.5. | The zoom is 2.5x about the viewport centre, then 32x, then 0.01x. | `tst_navigator_panel::typedZoomAppliesAndClamps` |
| nav_zoom_box_sync | Call `canvas->setZoom(1.5)` from outside the panel. | The box shows 150 and the canvas zoom stays 1.5 (no feedback). | `tst_navigator_panel::zoomBoxFollowsCanvas` |
| nav_zoom_buttons | Click Zoom In once, then until it disables; click Zoom Out until it disables. | One click equals `zoom*1.2`; Zoom In disables at 32x and Zoom Out at 0.01x. | `tst_navigator_panel::zoomButtonsStepAndStop` |
| nav_no_fit_buttons | Inspect the panel's buttons. | No button reads "Fit" or "100%"; the Zoom In and Zoom Out buttons exist. | `tst_navigator_panel::noFitOrActualButtons` |
| nav_proxy_default | Show a document with no stored proxy colour and grab the thumbnail. | `proxyColor()` is `#ff4a4a` and the proxy edge pixel is that colour. | `tst_navigator_panel::proxyDefaultColor` |
| nav_proxy_preset | Main window: show the Navigator, open its panel menu, and trigger Panel Options…; pick Green, accept, then build a new panel. | The row is enabled, the dialog opens, the proxy is Green, and the new panel loads Green from the session. | `tst_navigator_panel::panelMenuOpensOptions`, `tst_navigator_panel::proxyPresetPersists` |
| nav_proxy_custom | In Panel Options pick Custom… and accept the picker with #123456; click the swatch and accept with #654321; accept the dialog. | The proxy colour is #654321. | `tst_navigator_panel::proxyCustomColor` |
| nav_proxy_cancel | Pick Custom… and cancel the picker; then pick Green and cancel the dialog. | The combo returns to the previous entry and the proxy colour is unchanged. | `tst_navigator_panel::proxyCancelKeepsColor` |
| nav_proxy_drag | At 2x, press inside the proxy 10 px right of its centre and drag 20 px right. | The view centre moves by the drag mapped to document pixels and does not jump to the press point. | `tst_navigator_panel::proxyDragKeepsGrabOffset` |
| nav_proxy_click | At 2x, click the thumbnail outside the proxy. | The view centre is the clicked document point and the zoom is unchanged. | `tst_navigator_panel::clickOutsideRecentres` |
| nav_ctrl_drag | Ctrl-drag a rectangle over a quarter of the thumbnail and release. | The zoom fits the rectangle to the viewport, the view centre is the rectangle's centre, and the proxy matches the rectangle on its constraining axis. | `tst_navigator_panel::ctrlDragZoomsToArea` |
| nav_ctrl_click | Ctrl-press and release at one point at 2x. | The view recentres on the point and the zoom stays 2x. | `tst_navigator_panel::ctrlClickRecentres` |
