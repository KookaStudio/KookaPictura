# Test plan

| Scenario | Steps | Expected result | Coverage |
|---|---|---|---|
| warm | Inspect master triggers and compiler, registry and cache settings. | The GCC job warms compatible objects and retains registry reuse. | `ci_qt_metrics::check_workflow` |
| trusted | Simulate same-repository human PRs with write, maintain or admin access, including a public CONTRIBUTOR association. Inspect full-cache save gates. | New Rust and C++ objects can be saved on the PR ref with master fallback. Full caches remain restore-only. | `ci_qt_metrics::check_policy`, `ci_qt_metrics::check_workflow` |
| readonly | Exercise forks, bots, read or triage access, missing permissions and failed lookups. | CI keeps compiler caches read-only in each case. | `ci_qt_metrics::check_policy`, `ci_qt_metrics::check_workflow` |
| snapshot | Inspect step order and parse mixed language counters. | The Qt job captures a snapshot before CTest and report Rust and C++ separately. | `ci_qt_metrics::check_workflow`, `ci_qt_metrics::check_stats` |
| missing | Supply absent, malformed and idle snapshots. | Missing values remain distinct from zeros and reporting does not stop tests. | `ci_qt_metrics::check_stats`, `ci_qt_metrics::check_report` |
| pressure | Exercise usage reporting with complete and unavailable data. | Pressure indicators reflect available data and missing measurements do not block tests. | `ci_cache_maintenance::check_pressure` |
| cleanup | Supply caches from master and multiple PRs, then simulate reopening a PR. | Only entries for the exact closed PR ref are removed. | `ci_cache_maintenance::check_cleanup` |
