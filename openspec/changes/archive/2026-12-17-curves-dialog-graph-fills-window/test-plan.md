# Test plan

| Scenario | Steps | Expected result | Coverage |
| --- | --- | --- | --- |
| `CURVE-DIALOG-RESIZE` | Open the Curves dialog, grow it by 200x120 px, click the plot at 75% width and 50% height. | Graph grows by 200x120; the new point is at input 191, output 128 (+/-2). | `tst_curves_controls::curvesDialogGraphFillsWindow` |
