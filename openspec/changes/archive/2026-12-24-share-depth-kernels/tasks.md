# Tasks

## 1. Shared pointwise adjustments

- [x] 1.1 Add mixer_rounding_tracks_storage_depth and neutral_kernels_preserve_extended_samples from test-plan.md as Rust integration tests.
- [x] 1.2 Introduce the borrowed traversal adapter and unify the color kernels, leaving a single Selective Color helper family and one mixing formula.
- [x] 1.3 Consolidate mirrored tonal calculations and preserve depth-specific byte tables and float Exposure as covered by the native-depth tests.

## 2. Integration

- [x] 2.1 Run the pictura-adjust tests, including existing oracle and native-depth suites, with unchanged fixtures and tolerances.
