# Test plan

| Scenario | Steps | Expected result | Coverage |
| --- | --- | --- | --- |
| bif_ranges | Edit source and backdrop on Gray and RGB channels | Preview updates; unrelated channel groups survive | `tst_blend_if::ranges`, `tst_blend_if::preview` |
| bif_modes | Convert RGB to Indexed Color, open Blending Options on its layer and attempt editing and replacement | Selector, sliders and replacement disabled. Bridge refuses both operations and history stays unchanged | `tst_blend_if::unsupportedModes` |
| bif_document_channels | Edit final channels, reopen, exercise malformed data and render gray over black in RGB working buffers tagged CMYK and Lab | Correct channels and guarded replacement. CMYK source Black and Lab backdrop b each halve the gray value to 64. Lab ignores an extra fourth range | `tst_blend_if::documentChannels`, `pictura-render::document_channel_blend_if` |
| bif_group | Edit group ranges, save, reopen and blend Multiply over gray | Original backdrop retained, gate scales result and replacement requires consent | `tst_blend_if::passThroughGroup`, `pictura-render::pass_through_blend_if` |
| bif_split | Test black and white splits for source and backdrop at 0, 255, both endpoints and midpoint; drag to boundaries and reopen | Ordered linear fades, inclusive equal-endpoint steps, default extremes retained, no crossing and endpoints survive | `pictura-render::split_blend_if`, `tst_blend_if::split` |
| bif_history | Accept, undo and cancel changes | One undo state; cancellation restores typed and raw state | `tst_blend_if::history` |
| bif_save | Save and reopen edited PSD with additional channel groups | All ranges survive | `tst_blend_if::save` |
| bif_cache | Populate a cached prefix, then repeatedly edit a lower layer | Every preview and committed composite reflects the latest range | `pictura-render::blend_if_prefix_invalidation`, `pictura-render::cached_prefix_updates_blend_if_output`, `pictura-render::reduced_preview_updates_target_blend_if` |
