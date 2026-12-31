# Test plan

| Scenario | Steps | Expected result | Coverage |
|---|---|---|---|
| timings | Inspect both nextest invocations and artifact paths. | Each job publishes its own timings and JUnit from one invocation. | `ci_rust_tests::check_workflow` |
| compression | Inspect Cargo profiles and locked dependencies. | Compression overrides apply only to tests at level two. | `ci_rust_tests::check_profiles` |
| fixture | Compare repeated prepared and direct tile fetches. | Identical tile results. | `pictura-select::prepared_tile_fetch_matches_direct_fetch` |
| Push or pull request | Check triggers and classification. | Eligible pushes and PRs run all applicable jobs. | `classify-ci-paths::self_check` |
| A feature-branch push is covered once | Inspect push branch filters. | Only the PR event covers feature branches. | `ci_rust_tests::check_workflow` |
| Tests run under nextest | Inspect workspace invocation. | One complete workspace run without doctests. | `ci_rust_tests::check_workflow` |
| Lint and test run in parallel | Compare job dependencies. | Lint and each suite depend only on classification. | `ci_rust_tests::check_workflow` |
| The local fast gate uses nextest | Inspect local nextest arguments. | The full workspace runs without fail-fast. | `test_report_execution::nextest_is_separate` |
| The JUnit artifact is uploaded | Inspect both upload steps. | JUnit paths have distinct artifact names. | `ci_rust_tests::check_workflow` |
| The Qt app self-tests headlessly | Exercise the shared Qt executor. | One document smoke test. | `test_report_execution::single_selftest_capture` |
| External oracles are exercised | Inspect the setup and nextest environment. | Both runners install ImageMagick, psd-tools and ag-psd and report skips. | `ci_rust_tests::check_workflow` |
| vh_no_doctests | Read workspace library manifests. | Doctests stay disabled. | `ci_rust_tests::check_profiles` |
| Compiled artifacts are reused | Inspect Rust cache keys and write gates. | Distinct targets and master-only saves. | `ci_qt_metrics::check_workflow` |
| A runaway job is bounded | Inspect job timeouts. | Each job has a timeout. | `ci_rust_tests::check_workflow` |
| vh_ci_ctest_parallel | Exercise the CI Qt adapter. | The CPU budget sets the parallel level. | `test_report_execution::ci_adapter_uses_shared_executor` |
| vh_ci_no_pch | Inspect the Qt build command. | Precompiled headers stay disabled. | `ci_qt_metrics::check_workflow` |
| vh_ci_mold | Read Linux setup and Qt build steps. | The Qt job installs mold. | `ci_rust_tests::check_workflow` |
| ci_separate_jobs | Inspect the three dependencies and path filters. | Lint and both suites run independently. | `ci_rust_tests::check_workflow` |
| ci_render_nextest | Check the standalone command and gate outcomes. | No feature unification and either failure blocks the required status. | `ci_rust_tests::check_workflow` |
| ci_release_packaging | Inspect the packaging PR conditions. | Only release PRs can run packaging dry runs. | `ci_rust_tests::check_workflow` |
