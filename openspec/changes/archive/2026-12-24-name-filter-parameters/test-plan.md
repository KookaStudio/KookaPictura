| Scenario | Steps | Expected result | Coverage |
| --- | --- | --- | --- |
| `fc_named_values` | Fill every control by key and read values back | Each component matches and unknown keys fail | `pictura-filters::named_parameters_round_trip` |
| `fc_named_mirror` | Compare Qt keys with bridge descriptors and swap Lens Correction and Picture Frame rows | Named widgets, settings and tab membership follow the keys | `tst_filter_menu::rowsComeFromTheRustDescriptor`, `tst_lens_correction::customControlsFollowReorderedKeys`, `tst_picture_frame_dialog::reorderedLinesStayOnAdvancedPage` |
| `fc_named_depth` | Commit Lens Blur with present and absent sources | Resource id resolves only for available sources | `pictura-app::a_commit_re_materializes_the_source_slot` |
