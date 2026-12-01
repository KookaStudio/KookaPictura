# Tasks

## 1. Image metrics

- [x] 1.1 Write metric identity, PSNR, DSSIM, invalid-input and published CIEDE2000 reference tests named in the test plan.
- [ ] 1.2 Implement and document the metrics; verify with those tests.

## 2. Property tests

- [x] 2.1 Write the seeded property test named in the test plan, with failure persistence.
- [ ] 2.2 Verify the properties under the workspace test runner.

## 3. Fuzz and benchmarks

- [ ] 3.1 Add a bounded PSD cargo-fuzz target, a compact oversized-header test, and document its smoke command; verify by the test-plan smoke.
- [ ] 3.2 Add Criterion workloads for blur, resampling, compositing and ICC and document invocation; verify by the test-plan benchmark run.
- [ ] 3.3 Resolve and review development dependency lockfiles and licenses; verify root and standalone fuzz manifests with the repository dependency gate.

## 4. Integration

- [ ] 4.1 Review the source and verify the full change with the project gates when a build slot is assigned.
