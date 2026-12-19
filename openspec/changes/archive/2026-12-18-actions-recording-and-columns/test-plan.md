# Actions recording and columns test plan

| Scenario | Steps | Expected result | Coverage |
|---|---|---|---|
| `ap_tree_icons` | Render the Actions tree with the delegate, click an inclusion icon and a modal icon on a step | Each state cell paints one custom icon without a native check indicator; clicks toggle inclusion and modal and restore them | `tst_actions_default::iconColumnsRenderAndToggle` |
| `ap_tool_default` | Start a fresh window and load a session saved with the old off default | Allow Tool Recording is on in both, and a recorded Brush stroke appends one tool step | `tst_actions_default::oldSessionEnablesToolRecording`, `tst_actions_default::paintStrokeRecordsAndReplays` |
| `ae_record_ui_command` | Record an action, dispatch Select All and New Layer through the command bus (accepting the New Layer dialog), then stop and inspect steps | Select All records one empty-parameter command step; New Layer records one step with the confirmed layer name; replaying the New Layer action creates that layer | `tst_actions_default::uiCommandRecordsAutomatically`, `tst_actions_default::newLayerRecordsAndReplays` |
| `ae_crop_record_replay` | Record an action, drag a Crop tool box, commit the crop, stop, then play the action on a new document | One `image.crop` step records the crop rectangle and options; playback crops the new document to the same size | `tst_actions_default::cropRecordsAndReplays` |
| `ae_tool_default` | Record a Brush stroke with the default session and replay the action on a new document | The stroke is appended as one `toolStroke` step and replay paints the same region | `tst_actions_default::paintStrokeRecordsAndReplays`, `tst_actions_default::oldSessionEnablesToolRecording` |
