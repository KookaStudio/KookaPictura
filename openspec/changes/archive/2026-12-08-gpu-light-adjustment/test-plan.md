# Test Plan — gpu-light-adjustment

One row per scenario in the change's two spec deltas.

| Scenario | Steps | Expected | Coverage |
| --- | --- | --- | --- |
| `light_layer_create` | Trigger Layer > New Adjustment Layer > Light…, then Undo | Layer `Light` with the default block, selected; Undo removes it | `tst_light_adjustment::createsLightLayer` |
| `light_layer_composite` | Composite a Light layer (Exposure +1, Shadows +40) over pixels, then with a black mask | Equals a direct apply; masked, the pixels are unchanged | `pictura-render::light_layer_composites_like_direct_apply` |
| `light_properties_edit` | Set Exposure and Blacks in Properties, then Undo | Six controls; block and canvas update; Undo restores | `tst_light_adjustment::propertiesEditsSixControls` |
| `light_image_dialog` | Image > Adjustments > Light…, Highlights −60, accept | Opens at defaults; pixels equal a direct apply | `tst_light_adjustment::imageDialogAppliesDestructively` |
| `light_gpu_falls_back` | Removed: a Light layer now plans inline on the GPU instead of declining | The decline is gone; the layer plans as inline kind 8 | `pictura-render::gpu_plans_light_layer_inline` |
| `light_gpu_inline` | Plan an 8-bit document with a non-neutral Light layer | Accepted; the layer plans as inline kind 8 with the six floats | `pictura-render::gpu_plans_light_layer_inline` |
| `light_gpu_high_bit` | Plan a 16-bit document with a Light layer | `Err(UnsupportedDepth)` | `pictura-render::gpu_declines_high_bit_light_document` |
| `gpu_light_parity` | Composite Light layers (each stage alone, all stages, range limits, negatives) over the base and a full-range ramp on a Vulkan device | `Backend::Gpu`; ±1 LSB of `composite_rgba` | `pictura-render::light_layers_match_cpu`, `pictura-render::adjustment_layers_match_cpu` |
| `gpu_light_masked` | Same, Light layer with a gradient mask and opacity 180 | ±1 LSB of the CPU | `pictura-render::light_layers_match_cpu` |
| `gpu_light_raw_unchanged` | Render the Pictura Raw Basic stage against a direct Light apply | Byte-identical (`LightKernel` untouched) | `pictura-adjust::light_matches_pictura_raw_basic` |
