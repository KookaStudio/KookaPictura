# Test plan

| Scenario | Steps | Expected | Coverage |
|---|---|---|---|
| `me_coverage` | Compare the catalogue's ids with the enablement table's rows. | Every catalogue command has exactly one row; no row names an unknown id. | `pictura-script::table_covers_the_catalogue` |
| `me_no_document` | Start with no document; refresh the menus. | File > New, File > Open and Edit > Preferences > General are enabled; Image > Image Size, Select > All, Layer > New > Layer, Edit > Define Pattern and View > Zoom In are disabled. | `pictura-script::document_free_commands_stay_enabled`, `tst_menu_enablement::noDocumentGreysDocumentCommands` |
| `me_combined` | Register a command whose row is satisfied and whose provider returns false; then one whose row fails and whose provider returns true. | Both commands are disabled. | `tst_menu_enablement::rowAndProviderBothApply` |
| `me_snapshot` | Count calls to the document state provider while the registry refreshes and describes every command. | One call per refresh and one per describe. | `tst_menu_enablement::stateIsReadOncePerRefresh` |
| `me_filter_32` | Open a 32-bit RGB document. | Gaussian Blur is enabled; Artistic > Cutout and Noise > Median are disabled. | `pictura-script::filters_follow_the_help_depth_lists`, `tst_menu_enablement::thirtyTwoBitGreysFiltersAndAdjustments` |
| `me_filter_16` | Open a 16-bit RGB document. | Noise > Median is enabled; Artistic > Cutout and the Filter Gallery are disabled. | `pictura-script::filters_follow_the_help_depth_lists`, `tst_menu_enablement::sixteenBitGreysEightBitFilters` |
| `me_adjust_32` | Open a 32-bit RGB document. | Image > Adjustments > Levels and Layer > New Adjustment Layer > Vibrance are enabled; Image > Adjustments > Curves and Vibrance are disabled. | `pictura-script::adjustments_follow_the_help_depth_lists`, `tst_menu_enablement::thirtyTwoBitGreysFiltersAndAdjustments` |
| `me_filter_indexed` | Open an RGB document and convert it to Indexed Color. | Gaussian Blur is disabled. | `pictura-script::filters_refuse_bitmap_and_indexed`, `tst_menu_enablement::indexedColorGreysFilters` |
| `me_selection` | Open an RGB document with no selection, then run Select > All. | Deselect, Inverse and Modify > Feather are disabled, then enabled. | `pictura-script::selection_commands_need_a_selection`, `tst_menu_enablement::selectionCommandsFollowTheSelection` |
| `me_merge_down` | Open a document with only a Background. | Layer > Merge > Merge Layers is disabled. | `pictura-script::merging_needs_two_layers`, `tst_menu_enablement::mergeNeedsTwoLayers` |
| `me_greyed` | With no document, open the Image menu and press Image Size's shortcut. | Image Size… is in the menu and disabled; the shortcut does not run it. | `tst_menu_enablement::disabledStaysInMenuAndShortcutIsDead` |
| CS6 parity of approximated rows | Compare each `Approximated` row's greying with CS6 on the same document states. | Matches CS6. | manual: needs a running CS6 to compare against; no oracle exists |
