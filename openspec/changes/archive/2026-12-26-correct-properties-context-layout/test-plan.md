| Scenario | Steps | Expected result | Coverage |
| --- | --- | --- | --- |
| ppl_layout_rows | Show Transform, expand alignment, then inspect Document Canvas | Size and position align, rotation and flips fit below, Distribute expands below Align, Mode and depth stack under canvas dimensions | `tst_ui_scale::propertiesGroupsShareRows` |
| ppl_layout_hug | Open a wide pixel page | W and X retain natural width | `tst_ui_scale::propertiesFieldsHugTheirLabels` |
| dt_properties_hidden | Edit type, select the underlying background | Dynamic Text is hidden after changing context | `tst_dynamic_text::propertiesSectionEdits` |
