# Test plan

| Scenario | Steps | Expected result | Coverage |
|---|---|---|---|
| patterns | Run workspace nextest and inspect paint JUnit ownership and results. | Both original tests pass under pictura-paint. | `pictura-paint::scripted_pattern_geometry_and_determinism`, `pictura-paint::scripted_pattern_bounds`, `ci_rust_tests::check_patterns`, `ci_rust_tests::check_pattern_guard` |
| profile | Inspect test profile overrides. | Only app test optimization participates in the trial. | `ci_rust_tests::check_profiles` |
| evidence | Supply Cargo timings and matching bridge outputs and inspect CI wiring. | Summary and JSON expose duration and milestone bounds from the existing build. | `ci_bridge_timings::test_bridge_timings`, `ci_rust_tests::check_workflow` |
| missing | Supply stale, absent and incomplete evidence. | Missing measurements stay unavailable and do not block tests. | `ci_bridge_timings::test_missing_evidence` |
