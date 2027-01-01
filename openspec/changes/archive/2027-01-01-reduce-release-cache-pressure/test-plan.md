# Test plan

| Scenario | Steps | Expected result | Coverage |
|---|---|---|---|
| cbt_key_invalidation | Change compatible and incompatible inputs. | Incompatible build inputs change the restore prefix. | `ci_build_cache::self_test_identity_changes_with_build_input` |
| test_profile | Change only the workspace test profile. | The development tree identity stays stable. | `ci_build_cache::self_test_identity_changes_with_build_input` |
| warm | Simulate master push and dispatch. | Normal writes remain enabled. | `ci_qt_metrics::check_policy` |
| trusted | Simulate a trusted feature author. | PR-scoped writes remain enabled. | `ci_qt_metrics::check_policy` |
| readonly | Simulate fork and untrusted events. | Compiler caches remain read-only. | `ci_qt_metrics::check_policy` |
| release_pr | Simulate a trusted release branch and inspect SDK flags. | No compiler or Qt SDK writes. | `ci_qt_metrics::check_policy`, `ci_release_cache::check_workflows` |
| pressure | Exercise usage with and without quota data. | Available evidence is reported accurately. | `ci_cache_maintenance::check_pressure` |
| schedule | Inspect workflow triggers and checkout, then compare consecutive half-hour discovery slots. | Only scheduled runs at minutes 07 and 37 use trusted master code and advance discovery. | `ci_cache_maintenance::check_schedule` |
| cleanup | Simulate closing and reopening a PR during a scheduled sweep. | Only exact closed PR refs are cleaned. | `ci_cache_maintenance::check_cleanup` |
| priority | Supply competing cache entries under pressure. | Cleanup prioritizes reclaimable space within bounds. | `ci_cache_maintenance::check_cleanup` |
| packaging | Inspect the Release PR appimage, packages, macos and windows job logs and cache inventory for its merge ref. | Dry runs retain smoke coverage without new sccache, SDK or registry entries. | manual: feature PRs cannot trigger the Release PR packaging jobs or observe their cache writes |
| rb_win_zip | Inspect windows.yml and its windows job on the Release PR for the portable smoke step. | The extracted archive passes the headless check. | `ci_release_cache::check_workflows` |
| rb_win_installer | Inspect windows.yml and its windows job on the Release PR for the installer round trip. | The installed binary passes and uninstall removes it. | `ci_release_cache::check_workflows` |
| rb_win_sccache | Supply writable release statistics. | Writes or hits pass and outages generate warnings. | `ci_release_cache::check_backend` |
| rb_win_cold | Supply grouped hits, cold misses, idle output and backend failures. | Only healthy activity passes the dry run. | `ci_release_cache::check_backend` |
