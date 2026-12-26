# Test plan

| Scenario | Steps | Expected result | Coverage |
| --- | --- | --- | --- |
| A stroke before Alt-click is refused | Press without a sample | No history | `tst_stamp_hold::localClone` |
| A stroke copies the source | Sample red and paint 30 px right | Red and one state | `tst_stamp_hold::localClone` |
| Aligned keeps the offset | Paint 10 px further right | Next source colour | `tst_stamp_hold::localClone` |
| stamp_donor | Sample another RGB document and paint at the same coordinates | Donor preview and pixels, target history only | `tst_stamp_hold::cloneDonor`, `tst_clone_source_overlay::crossDocumentHealingPreview` |
| stamp_refused | Try grayscale and CMYK donors on RGB, then close a matching donor | Refusal, unchanged image and offset | `tst_stamp_hold::cloneRefusal`, `tst_stamp_hold::cloneDonor` |
| stamp_replay | Record an external clone, close the donor and replay on a two-colour target | Playback fails without painting or history | `tst_actions_tools::externalCloneRefusesReplay` |
| An aligned stroke paints the document-pinned tile | Stamp across x=32 | Both checker colours | `tst_stamp_hold::patternImpressionist` |
| Unaligned pins the tile to the stroke | Stamp at x=40 | Light corner | `tst_stamp_hold::patternImpressionist` |
| stamp_jitter | Toggle Impressionist, repeat a stroke and restore settings | Repeatable variation and persisted flag | `pictura-paint::impressionist_respects_origin`, `tst_stamp_hold::patternImpressionist`, `tst_actions_tools::patternStampRecordsAndReplays` |

## Existing Clone Source panel regressions

| Scenario | Steps | Expected result | Coverage |
| --- | --- | --- | --- |
| Auto Hide during painting | Cancel a Clone Stamp stroke, then move the pointer. Cancel a Healing Brush session separately. | Clone preview returns without history. Healing cancellation still invalidates its sample. | `tst_clone_source_overlay::autoHide`, `tst_clone_source_overlay::healingSourceCancelled` |
| Grouped controls at narrow size | Enlarge the font at the minimum dock width and tab between controls | Editors meet their minimum hints and remain visible without overlap | `tst_clone_source_overlay::narrowPanelLayout` |
