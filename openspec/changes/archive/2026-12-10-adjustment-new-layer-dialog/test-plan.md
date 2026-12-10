# Test plan

This plan covers `adjustment-new-layer-dialog` (#1810): changes to
`imaging/adjustment-layers` and `ui/adjustments-panel`.

The Qt cases drive the real main window offscreen. A `QTimer::singleShot`
finds the visible `LayerNewDialog` (runDialog shows it without a modal hint),
fills its fields, and accepts or rejects it. Alt on an icon is a
`QTest::mouseClick` with `Qt::AltModifier`. Alt on a panel-menu row is
`PanelGroup::setLastMenuModifiersForTest`.

| Scenario | Steps | Expected | Coverage |
|---|---|---|---|
| `adj_layer_menu_dialog` | Trigger Layer > New Adjustment Layer > Levels…; in the dialog set name `Tone`, Red, Multiply, opacity 128, clipping; OK | Name field seeded `Levels 1`, fully selected; no `layerNewNeutral` check in the dialog; one Levels layer `Tone`, selected, Red, `mul `, opacity 128, clipped; history +1 | `tst_adjustments_panel::layerMenuOpensNewLayerDialog` |
| `adj_layer_menu_cancel` | Trigger Layer > New Adjustment Layer > Curves…; Cancel | Dialog seen; layer and history counts unchanged | `tst_adjustments_panel::layerMenuDialogCancelCreatesNothing` |
| `adj_dialog_document_closed` | Open documents A and B (B active); trigger Layer > New Adjustment Layer > Levels…; in the dialog close B, then OK | A's layer count unchanged; no crash | `tst_adjustments_panel::documentClosedUnderDialogGetsNoLayer` |
| `adj_layer_commands_modal` | Read `modal_ids()` against every `layer.new.adjustment.layer.*` catalogue entry | All 17 present | `pictura-script::adjustment_layer_commands_are_modal` |
| `adj_new_layer_options` | Build a Levels layer with options, then with an empty name and an unknown blend key | Options applied; defaults kept | `pictura-app::new_layer_options_apply_to_adjustment_layer` |
| `adj_icon_alt_dialog` | Alt-click the Levels icon; name `Alt Levels`; OK | One Levels layer `Alt Levels`, selected | `tst_adjustments_panel::altClickIconOpensNewLayerDialog` |
| `adj_icon_transform_pending` | Mark a transform pending on the Layers panel; Alt-click the Levels icon | No dialog; layer count unchanged | `tst_adjustments_panel::pendingTransformBlocksIcon` |
| `adj_panel_menu_dialog` | Trigger the panel menu's Levels row with no modifier; OK; set Alt as the last menu modifier; trigger it again; OK | Dialog offered `Levels 1`, then `Levels 2`; both layers added; history +2 | `tst_adjustments_panel::panelMenuOpensNewLayerDialog` |
| `adj_panel_menu_cancel` | Trigger the panel menu's Curves row; Cancel | Dialog seen; layer and history counts unchanged | `tst_adjustments_panel::panelMenuDialogCancelCreatesNothing` |
