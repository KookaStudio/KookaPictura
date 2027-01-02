# Test plan

| Scenario | Steps | Expected | Coverage |
| --- | --- | --- | --- |
| Direct tool invocation | Convert to both depths, start and cancel each tool | Accepted, pixels and history unchanged | `tst_mode_availability::hdrTools` |
| Fine colour changes | Stroke a sub-byte step with all three tools, cancel | Native changes, dirty bounds, exact restoration | `pictura-paint::retouch_sub_byte_edge` |
| Signed HDR colour | Blur, sharpen and drag a signed float edge, cancel | HDR result, matching mirror and exact restoration | `pictura-paint::retouch_signed_hdr_edge` |
| Sample All Layers at native depth | Supply a float composite to Blur and Smudge | Values above white transfer to the native layer | `pictura-paint::retouch_samples_scene_colour` |
| Live Smudge pickup | Drag over a partially transparent native target beneath another layer, then cancel | Each pickup includes the upper layer once and cancellation restores native colour and alpha | `pictura-paint::smudge_resamples_live_stack` |
