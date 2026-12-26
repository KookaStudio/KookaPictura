# Test plan

| Scenario | Steps | Expected result | Coverage |
| --- | --- | --- | --- |
| Docked target | Click a target tab and send Alt to the previous group, or drag Brush into the target leaving other source tabs. Hide Channels and reopen it | Channels joins the target as its selected tab and leaves the source | `tst_panel_host::menuPlacement` |
| Existing placement | Reopen before any input, repeat after a menu-only rail opening in another group, and request visible Channels after clicking another group | Channels stays selected in its own group | `tst_panel_host::menuPlacement` |
| Rail target | Open a target icon and reopen Channels, then switch to Color with the presentation toggle | Flyout selects Channels and the strip includes it in the target, then highlights Color | `tst_panel_host::menuPlacement` |
| m43_flyout | Open Color on the rail between two normal columns, hide Color to activate Swatches, close the outer group, move the shell and close the flyout during another move. Repeat on either side with child and top-level overlays | The same flyout follows the live Swatches icon edge after layout and stays closed after dismissal | `tst_panel_host::railFlyoutTracksColumn` |
| Floating target | Float and click the target and reopen Channels, then switch its owner to icon mode and request Color through the presentation toggle | The same overlay selects Channels and then Color without opening a flyout | `tst_panel_host::menuPlacement` |
| Workspace round trip | Reopen Channels in a second column and reapply the saved layout | Channels and target remain together in the second column | `tst_panel_host::menuPlacement` |
