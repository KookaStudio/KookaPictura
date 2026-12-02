# PSD fuzz target

Install cargo-fuzz and a supported nightly toolchain. From the repository root, run a bounded smoke:

```sh
bash scripts/with-build-lock.sh -- cargo +nightly fuzz run psd -- -max_total_time=60 -max_len=1048576
```

The parser uses small explicit dimension, allocation, document and tile limits. Save reviewed crash reproducers for regression.

Run the Criterion target through the build-lock wrapper with `cargo bench -p pictura-testkit --bench image_kernels`. Collect a baseline on a dedicated machine before selecting any threshold.

The standalone fuzz workspace has its own dependency graph. Run the dependency policy check for both the root workspace and the fuzz manifest before delivery; root-only checks do not cover the fuzz graph.
