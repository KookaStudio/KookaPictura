# Test plan

| Scenario | Steps | Expected result | Coverage |
|---|---|---|---|
| runtime | Package a fixture and inspect the runner setup. | Executable runtime and dependencies survive transfer. | `ci_qt_shards::test_runtime`, `test_report_execution::ci_adapter_uses_shared_executor` |
| partition | Mix timed and new entries and assign twice. | Four deterministic groups cover every entry once. | `ci_qt_shards::test_partition` |
| local | Invoke the shared executor without split flags. | Existing local execution still runs the full suite. | `test_report_execution::ci_adapter_uses_shared_executor` |
| merge | Combine four fixture outputs with timestamps. | Merged reports and last-shard duration are available. | `ci_qt_shards::test_merge`, `ci_qt_metrics::check_report` |
| failure | Omit, duplicate or corrupt results and simulate failed or skipped producers. | The gate rejects incomplete coverage. | `ci_qt_shards::test_failures`, `ci_qt_pipeline::check_results` |
| retry | Supply multiple attempts and a different build. | Only latest results for this build are used. | `ci_qt_pipeline::check_results` |
| publish | Inspect master conditions, handoff and publication order. | No full PR transfer or pre-success save. | `ci_qt_metrics::check_workflow` |
| cbt_cache_contents | Exercise the build tree manifest and restore inputs. | Registered executables belong to the complete cached tree. | `ci_build_cache::self_test_missing_qt_executable_rejected` |
| cbt_source_same_key | Restore unchanged inputs with new timestamps. | Compatible sources reuse the existing cache. | `ci_build_cache::self_test_source_times_normalized` |
| cbt_pr_no_save | Inspect PR cache conditions. | No full save. | `ci_qt_metrics::check_workflow` |
| cbt_master_save | Inspect publication dependencies. | One save after success. | `ci_qt_metrics::check_workflow` |
| cbt_single_writer | Exercise staged builds. | One writer. | `test_report_execution::one_ninja_writer` |
| qe_ci_shared | Inspect CI invocation for each stage. | Shared implementation handles all stages. | `test_report_execution::ci_adapter_uses_shared_executor` |
| qe_local_adapter | Inspect local adapter. | Local gates use shared implementation. | `test_report_execution::local_adapter_uses_shared_executor` |
| qe_nextest_separate | Exercise default mode. | Nextest finishes first. | `test_report_execution::nextest_is_separate` |
