# Test plan

| Scenario | Steps | Expected result | Coverage |
| --- | --- | --- | --- |
| Docked target | Click a target tab, hide Channels in the source and request it again | Channels joins the target as its selected tab and leaves the source | `tst_panel_host::menuPlacement` |
| Existing placement | Reopen before any input, then request visible Channels after clicking another group | Channels stays selected in its own group | `tst_panel_host::menuPlacement` |
| Rail target | Open a target icon and reopen Channels, then switch to Color with the presentation toggle | Flyout selects Channels and the strip includes it in the target, then highlights Color | `tst_panel_host::menuPlacement` |
| Floating target | Float and click the target and reopen Channels, then switch its owner to icon mode and request Color through the presentation toggle | The same overlay selects Channels and then Color without opening a flyout | `tst_panel_host::menuPlacement` |
| Workspace round trip | Reopen Channels in a second column and reapply the saved layout | Channels and target remain together in the second column | `tst_panel_host::menuPlacement` |
