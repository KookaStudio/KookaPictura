# Loading card test plan

| Scenario | Steps | Expected result | Coverage |
| --- | --- | --- | --- |
| `lt_wrapped_name` | Delay a PSD open with spaced and underscore-only names that wrap to multiple lines, including a longer name requiring at least three. Check the minimum page height at the narrowest card width. Measure the card against its page and the visible controls against the card. | The card is centered on both axes and the label fits every line at its width. The phase, bar, percentage and Cancel remain inside the card without overlap. | `tst_loading_tab::progressCardFitsFilename` |
| `lt_compact_name` | Delay a PSD open with short names including literal markup. Verify plain text and measure the card and label. | The centered card allocates one line for the name and stays at its preferred height for its width. | `tst_loading_tab::progressCardFitsFilename` |
