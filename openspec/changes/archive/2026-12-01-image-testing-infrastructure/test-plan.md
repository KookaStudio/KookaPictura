# Test plan

| Scenario | Steps | Expected result | Coverage |
|---|---|---|---|
| metrics_identity | Compare identical images | Infinity PSNR, zero DSSIM | `pictura-testkit::metrics_identity` |
| metrics_psnr | Compare samples with known squared error | Expected PSNR | `pictura-testkit::metrics_psnr` |
| metrics_dssim | Compare 9×1 black and white images | Known DSSIM for full and clipped windows | `pictura-testkit::metrics_dssim` |
| metrics_invalid | Compare invalid, short, extra, overflowing or mismatched images | Errors returned | `pictura-testkit::metrics_invalid` |
| metrics_lab | Compare published Lab pairs | Reference differences within rounding | `pictura-testkit::metrics_lab` |
| metrics_properties | Generate fixed-seed inputs | Identity and symmetry hold; failures replay | `pictura-testkit::metrics_properties` |
| metrics_fuzz | Run the documented bounded cargo-fuzz smoke | Target handles input without panic | manual: libFuzzer requires a separately installed nightly toolchain and timed execution |
| metrics_fuzz_budget | Parse a compact oversized PSD header with the fuzz budget | Parser rejects it | `pictura-codec::fuzz_budget_rejects_oversized_header` |
| metrics_bench | Run the Criterion benchmark target | Four deterministic workloads execute | manual: benchmark timing requires a dedicated build slot and is not a unit-test assertion |
