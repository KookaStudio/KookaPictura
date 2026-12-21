# Test plan

| Scenario | Steps | Expected | Coverage |
|---|---|---|---|
| `ml_footer_commands` | Toggle the Window menu action, resize the footer, close it from the flyout, and record a Ruler measurement. | The footer is below the canvas and within the side rails, the canvas responds to resizing, and recording reopens the same table. | `tst_measurement_log::footerCommands` |
| `ml_footer_session` | Open and resize the footer, temporarily hide and restore workspace panels, then restore the saved layout and a legacy layout. | The saved open state and height survive restoration, and a legacy visible log opens as a footer. | `tst_measurement_log::footerSession` |
