# Test plan

| Scenario | Steps | Expected result | Coverage |
| --- | --- | --- | --- |
| `history_window_reveal` | Hide History with its Window action and trigger it again. | The action is checked and History is visible inside the flyout on a collapsed rail. | `tst_search_bar::historyRailReveal` |
| `history_search_reveal` | Hide History again, select its panel result in Help Search and press Enter. | The checked action corresponds to visible History content in a rail flyout with an outline matching its bounds. | `tst_search_bar::historyRailReveal` |
