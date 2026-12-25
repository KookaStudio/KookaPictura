# Test plan

| Scenario | Steps | Expected result | Coverage |
| --- | --- | --- | --- |
| Explicit blend coverage | Scan both dispatch bodies of the final WGSL without an adapter and compare IDs by route. | Each canonical ID appears once in its expected route, including Normal. | `pictura-render::blend_shader_matches_rust_dispatch` |
| Missing branch behind a default | Remove a scalar and an RGB case in separate copies, keeping defaults intact. | Both checks fail and identify the missing ID. | `pictura-render::blend_scan_rejects_missing_cases` |
| Invalid branch inventory | Duplicate a case, inject an unknown ID and swap IDs between routes in separate copies. | Extra branches fail independently of omissions. Swapped routes fail with unchanged case counts. | `pictura-render::blend_scan_rejects_invalid_cases` |
| Canonical modes and exceptions | Enumerate the shared parity slice and map its entries and the two exceptions to IDs. | IDs 1 through 26 appear once. PassThrough shares Normal's ID and Dissolve maps to zero. Neither is listed separately. | `pictura-render::gpu_blend_inventory_is_canonical` |
| All modes retain pixel parity | On a supported device, composite every generated mode scene through CPU and GPU paths. | GPU dispatch succeeds for every mode with at most one LSB difference per byte. | `pictura-render::gpu_matches_cpu_within_one_lsb` |
