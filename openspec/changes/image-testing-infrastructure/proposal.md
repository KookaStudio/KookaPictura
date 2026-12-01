# Proposal

## Why

The existing testkit measures byte differences but cannot express perceptual or signal quality, and the project lacks reusable property, fuzz, and benchmark entry points for image code.

## What Changes

- Add image quality metrics with explicit input domains and invalid-input handling.
- Add reproducible property checks for image operations and a bounded parser fuzz target.
- Add Criterion benchmarks for representative image kernels without asserting an unmeasured performance threshold.

## Capabilities

### New Capabilities

- `verification/image-testing-infrastructure`: image metrics and reproducible property, fuzz, and benchmark entry points.

### Modified Capabilities

None.

## Impact

Testkit, engine test and benchmark targets, and a standalone fuzz package. Development-only dependencies provide perceptual comparison, property generation, libFuzzer integration, and statistical benchmarking; they do not affect the application runtime. Baseline collection and performance gates require a measured build slot.
