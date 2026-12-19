# Test plan

Automated Qt tests cover every scenario; no local build was run because Docker
handles verification in this session.

| Scenario | Steps | Expected result | Coverage |
|---|---|---|---|
| mx_popup_open | Right-click the canvas with Mixer Brush active. | Compact picker opens at pointer with preview, Size/Hardness, Spacing/Angle/Roundness, Size Control and hidden grid. | `tst_mixer_brush::brushPopupOpens` |
| mx_popup_edit | Edit Size, Hardness, Spacing, Angle and Roundness in the popup and change shared options externally. | PaintOptions and controls update live both ways. | `tst_mixer_brush::brushPopupEditsLive` |
| mx_popup_pressure | Select Pen Pressure/Stylus Wheel with no tablet pressure, then enable pressure and select again. | Dynamics update and warning follows availability. | `tst_mixer_brush::brushPopupSizePressureWarning` |
| mx_popup_dismiss | Dismiss the open popup with Escape and with an outside pointer press. | Popup hides in both cases. | `tst_mixer_brush::brushPopupDismisses` |
| mx_bar_order | Build the Mixer options page and inspect layout order. | Controls match the specified CS6 order and Custom preset. | `tst_mixer_brush::optionsBarOrderAndBindings` |
| mx_bar_bindings | Edit every Mixer bar field and activate its toggles/buttons. | Mixer, Paint, sample-all, panel toggle and brush popup respond. | `tst_mixer_brush::optionsBarOrderAndBindings` |
| ccm_mixer_popup | Route a Mixer canvas right-click. | Shared brush popup request fires and picker opens. | `tst_mixer_brush::brushPopupOpens` |
| bpp_mixer_compact | Open the shared picker with Mixer active. | Compact controls visible, preview drawn, preset grid hidden. | `tst_mixer_brush::brushPopupOpens` |
| bpp_mixer_live | Change tip fields and shared PaintOptions. | Compact fields and preview stay in sync. | `tst_mixer_brush::brushPopupEditsLive` |
| bpp_mixer_warning | Choose a pressure Size Control without/with tablet pressure. | Warning icon appears only when unsupported. | `tst_mixer_brush::brushPopupSizePressureWarning` |
