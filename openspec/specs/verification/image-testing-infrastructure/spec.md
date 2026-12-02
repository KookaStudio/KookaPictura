# verification/image-testing-infrastructure Specification

## Purpose
Provide reusable image-quality measures and reproducible tools for testing image-processing behavior.

## Requirements

### Requirement: Image quality metrics
The testkit SHALL provide PSNR for equal-sized nonempty normalized scalar samples, DSSIM for equal-sized nonempty grayscale images, and CIEDE2000 for pairs of CIELAB colors. It SHALL require checked width × height to equal both DSSIM sample lengths and reject mismatched dimensions, overflow, empty input, and non-finite or out-of-range normalized image samples. PSNR SHALL be positive infinity for identical images. DSSIM SHALL average (1 − SSIM) / 2 over non-overlapping 8×8 grayscale windows clipped at edges, using population variance and constants 0.01² and 0.03². The color metric SHALL accept finite Lab components in -10000 to 10000, reject values outside that range, and agree with published CIEDE2000 reference pairs.

#### Scenario: Signal and structural identity [metrics_identity]
- **WHEN** identical valid images are compared
- **THEN** PSNR is positive infinity and DSSIM is zero within numerical precision

#### Scenario: Different signal [metrics_psnr]
- **WHEN** normalized samples with a known mean squared error are compared
- **THEN** PSNR equals the value derived from that error

#### Scenario: Structural difference at an edge [metrics_dssim]
- **WHEN** a 9×1 black image is compared with a white image
- **THEN** DSSIM equals the known result for the full and clipped edge windows

#### Scenario: Invalid images [metrics_invalid]
- **WHEN** dimensions disagree, their product overflows, sample arrays are short or extra, data are empty, or a sample is non-finite or outside zero to one
- **THEN** the metric reports an error

#### Scenario: Published color differences [metrics_lab]
- **WHEN** published Lab reference pairs are compared
- **THEN** CIEDE2000 agrees with their expected values within rounding precision

### Requirement: Reproducible property checks
The workspace SHALL include property-based checks with deterministic seeds for image comparison invariants and persist failing cases for replay.

#### Scenario: Generated comparisons [metrics_properties]
- **WHEN** the property suite runs
- **THEN** generated valid inputs exercise identity and symmetry, and failures identify reproducible cases

### Requirement: Parser fuzz entry point
The repository SHALL provide a cargo-fuzz target for the PSD parser with bounded input size, explicit small dimension, allocation, document, and tile budgets, and a documented bounded smoke invocation. An automated fixture SHALL verify rejection of a compact PSD claiming oversized dimensions.

#### Scenario: Arbitrary PSD input [metrics_fuzz]
- **WHEN** the fuzz target receives arbitrary bytes within its input limit
- **THEN** it passes them to the parser without assuming success, except when the PSD dimension guard rejects them

#### Scenario: Oversized compact PSD [metrics_fuzz_budget]
- **WHEN** a compact PSD header claims dimensions beyond the fuzz budget
- **THEN** the fuzz dimension guard rejects it before decoding

### Requirement: Benchmark entry points
The repository SHALL provide Criterion benchmarks for representative blur, resampling, compositing and ICC operations using deterministic inputs. The benchmarks SHALL not impose an unmeasured regression threshold.

#### Scenario: Deterministic benchmark workloads [metrics_bench]
- **WHEN** a developer runs the benchmark target
- **THEN** all four named workloads are measured with deterministic inputs and results are consumed
