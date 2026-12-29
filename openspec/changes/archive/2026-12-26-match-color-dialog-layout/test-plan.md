# Test plan

| Scenario | Steps | Expected result | Coverage |
| --- | --- | --- | --- |
| Inspect and resize Match Color | Show a named RGB image, open the dialog and enlarge it | Target identity, nested groups, slider positions and right actions remain aligned | `tst_match_color::dialogLayout`, `tst_match_color::slidersAreLaidOutWithTheirFields` |
| Switch statistics sources | Open differently colored documents with different selections, enable source selection, switch from Merged to a partial layer and back to None | Thumbnail distinguishes the merged image from the transparent area of the layer, disabled source selection clears and None restores the target | `tst_match_color::sourceFeedback`, `tst_match_color::ignoreSelectionSpansTheWholeLayer` |
