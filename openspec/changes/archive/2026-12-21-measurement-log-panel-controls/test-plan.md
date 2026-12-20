# Test Plan

| Scenario | Steps | Expected result | Coverage |
| --- | --- | --- | --- |
| `ml_panel_menu` | Open the footer flyout, then expand the scale and data-point menus. | The menu groups are ordered, and both submenus use the same commands and active state as Image > Analysis. | `tst_measurement_log::footerMenu` |
| `ml_panel_actions` | Select all from the toolbar, deselect from the menu, and choose a measurement to delete or export. | The menu and toolbar share enabled states and operations, and selected export retains the table projection. | `tst_measurement_log::footerActions`, `tst_measurement_log::exportProjectsVisibleTable` |
| `ml_footer_commands` | Open, resize and close the footer, then record a Ruler measurement. | The footer resizes beneath the canvas and reopens with the recorded row. | `tst_measurement_log::footerCommands` |
| `ml_footer_session` | Hide and restore panels, then restore both a saved footer and a legacy layout. | Footer visibility and height persist, and a legacy side-rail log moves to the footer. | `tst_measurement_log::footerSession` |
| `ml_panel_auto` | Toggle Auto Display off, close the footer, record, and restore the saved settings. Reenable Auto Display and record again. | Background recording succeeds, manual Window open still works, the off value persists, and reenabling restores automatic reveal. | `tst_measurement_log::footerAutoDisplay` |
| `ml_panel_dock` | Drag the footer tab to a side group or rail and dock the resulting group at the lower canvas edge. | The footer collapses after the tab leaves, and the same log returns below the canvas. | `tst_measurement_log::footerDocking` |
| `ml_panel_dock_restore` | Save side placement, close the panel and restore the session. | The Window and Record commands reveal the side placement, and a fresh layout defaults to the bottom. | `tst_measurement_log::footerDocking` |
