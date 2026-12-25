# Tasks

## 1. Device-free tests

- [x] 1.1 Write `blend_shader_matches_rust_dispatch` to compare scoped WGSL cases with the Rust routes and report mismatched IDs.
- [x] 1.2 Write `blend_scan_rejects_missing_cases` to demonstrate omissions fail in either route with defaults intact.
- [x] 1.3 Write `blend_scan_rejects_invalid_cases` to demonstrate duplicate, unknown and misplaced cases fail.
- [x] 1.4 Write `gpu_blend_inventory_is_canonical` to check the 26 IDs, alias and sentinel without opening a device.

## 2. Shared blend mapping

- [x] 2.1 Generate the exhaustive mode mapping and parity slice together. Replace the integration suite's local list and confirm the canonical inventory test covers the shared slice.
- [x] 2.2 Emit explicit scalar and RGB branches and named Fill constants from the same rows. Confirm the shader checks in section 1 cover both dispatches and exclude unrelated switches.

## 3. Integration

- [x] 3.1 With implementation complete, run the GPU-enabled render tests without a device and confirm the new checks and existing shader checks pass.
- [x] 3.2 Run the GPU parity suite on a supported adapter and confirm `gpu_matches_cpu_within_one_lsb` and existing Fill and shader tests pass with unchanged tolerances.
