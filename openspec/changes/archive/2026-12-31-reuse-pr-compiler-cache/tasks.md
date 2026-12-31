## 1. Automated coverage

- [x] 1.1 Add ci_qt_metrics checks for workflow policy, statistics and reports (check_workflow, check_stats, check_report).
- [x] 1.2 Add ci_cache_maintenance checks for cache pressure and exact-ref cleanup (check_pressure, check_cleanup).

## 2. CI changes

- [x] 2.1 Warm both compiler configurations on master and scope compiler writes to trusted runs while retaining restore policies.
- [x] 2.2 Capture language statistics before CTest and report unavailable measurements accurately.
- [x] 2.3 Report repository pressure and clean up closed pull request entries.
- [x] 2.4 Document the cache policy and measurement behavior in DEVELOPING.md.
