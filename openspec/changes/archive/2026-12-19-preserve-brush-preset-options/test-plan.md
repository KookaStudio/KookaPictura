# Test Plan

| Scenario | Steps | Expected result | Coverage |
| --- | --- | --- | --- |
| bpo_geometry | Stamp a 90° brush at 50% roundness, save and select it, then stamp again | Both stamps are tall and have approximately the same dimensions | tst_extended_brush_tips::newBrushKeepsDabGeometry |
| bpo_size | Save both size options, round-trip a native library, and select each preset after resizing; invoke Use Sample Size on the uncaptured preset | Only the captured preset changes size on selection and the button restores the uncaptured sample's size | tst_extended_brush_tips::newBrushOptionsRoundTrip |
| bpo_settings | Save both tool-settings options, round-trip a native library, change tool settings, and select each preset | Only the included settings restore opacity, flow, and mode | tst_extended_brush_tips::newBrushOptionsRoundTrip |
| bpo_legacy | Define a sampled brush without a New Brush size choice and select it at a different current size | Its original sample diameter is applied | tst_extended_brush_tips::sampleSizeAndHardnessFollowTheTip |
