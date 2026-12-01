# Design

## Context

The existing byte comparator is retained. The test strategy describes proposed thresholds, not validated acceptance limits; no Photoshop parity is implied by numeric metrics alone.

## Goals / Non-Goals

The new interfaces expose metric inputs and invalid cases explicitly. They do not perform color management, decoding, alpha compositing, automated golden capture, or performance gating. Callers must choose a common representation before comparing.

## Decisions

PSNR uses normalized scalar samples and an explicit unit peak. DSSIM uses grayscale luminance on a documented window and boundary policy, rather than silently converting arbitrary RGB or alpha. CIEDE2000 consumes Lab values rather than choosing an ICC profile. Reject invalid data rather than producing misleading NaNs. Lab components are bounded to ±10000, far beyond ordinary CIELAB values while keeping intermediate powers finite.

Use proptest for reproducible generation and shrinking, cargo-fuzz/libFuzzer for untrusted parser input, and Criterion for statistical benchmarks. These development dependencies provide facilities absent from the workspace; keeping them confined to tests, benches, or the standalone fuzz package avoids application dependencies. Benchmark workloads cover four proposed kernel classes; collecting baselines requires an assigned build slot and no threshold is inferred.

## Risks / Trade-offs

- Different DSSIM implementations use different scales and windows → specify the exact calculation and test known cases.
- New dependencies require lockfile and license review → resolve and verify before delivery.
- Fuzzing can allocate on malformed dimensions → bound input, inspect complete PSD header dimensions first while forwarding incomplete or non-PSD inputs, and call read_psd_within with explicit small limits for dimensions, individual allocations, document bytes and tiled bytes.

## References

- [Wang et al., Structural Similarity](https://ece.uwaterloo.ca/~z70wang/research/ssim/). The testkit uses the local SSIM formula with its own uniform, non-overlapping windows.
- [Sharma, Wu and Dalal, CIEDE2000 reference pairs](https://hajim.rochester.edu/ece/sites/gsharma/ciede2000/).
