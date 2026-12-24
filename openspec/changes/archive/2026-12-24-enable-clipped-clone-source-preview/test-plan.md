| Scenario | Steps | Expected result | Coverage |
| --- | --- | --- | --- |
| Overlay controls and slot settings | Edit a slot, switch away and return. | Each slot retains its own settings. | tst_clone_source_overlay::controlsAndSlots |
| [clone_default_hover] | Alt-click with both tools, move, zoom, disable and sample again. | Source pixels appear within the tip, outside pixels and history stay unchanged, opt-out persists. | tst_clone_source_overlay::defaultSamplePreview |
| [clone_other_document] | Sample in one document and hover in a second. Close the donor. | Source content follows the selected document and clears on close. | tst_clone_source_overlay::crossDocumentHealingPreview |
| [clone_alt_crosshair] | Hold Alt over a preview, resample, release without moving and deactivate the window for both tools. | Crosshair alone while sampling, previews return on release and clear on focus loss. | tst_clone_source_overlay::altSamplingCrosshair |
| [clone_pan_preview] | Pan with Space and middle drag on both tools, change overlay state mid-drag, then release normally, with Alt, after leaving or after deactivation. | No donor during pan. Release restores pixels at the new pointer only when eligible. History is unchanged. | tst_clone_source_overlay::panHidesSourcePreview |
