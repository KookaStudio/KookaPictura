# Test plan

| Scenario | Steps | Expected | Coverage |
|---|---|---|---|
| `pt_baselines` | Read the baseline declarations and assessment history. | Frozen versions, sources, dates, and commits are present. | `check-parity::baseline_header`, `check-parity::baseline_history` |
| `pt_cs6_editions` | Check an Extended-only capability. | The Standard cell is N/A with an edition reason. | `check-parity::na_requires_reason` |
| `pt_cc_retired` | Check a retired CC capability. | Its CC cell has a retirement source. | `check-parity::na_requires_reason` |
| `pt_cc_added` | Check a CC-only capability. | Both CS6 cells have an addition reason and source. | `check-parity::na_requires_reason`, `check-parity::token_errors` |
| `pt_cc_researched` | Check addition and retirement source tokens. | Their references resolve to the declared baseline sources. | `check-parity::token_errors` |
| `pt_baseline_history` | Render a new snapshot while live counts have changed. | The new row uses live counts and older snapshots still validate. | `check-parity::snapshot_self_check` |
| `pt_snapshot_validation` | Check duplicate, malformed, and inconsistent snapshots. | The checker rejects each. | `check-parity::snapshot_self_check` |
| `pt_update_rule` | Check the inventory and contributor instructions. | They require the row and roadmap edits together. | manual: review the same-PR rule in the contributor prose |
| `pt_drift` | Inject obsolete shared report fields into the inventory. | Each is rejected. | `check-parity::report_self_check` |
| `pt_duplicate_id` | Duplicate a capability ID. | Validation fails. | `check-parity::duplicate_ids_rejected` |
| `pt_missing_evidence` | Remove the evidence path from a complete row. | Validation fails. | `check-parity::evidence_paths_exist` |
| `pt_na_reason` | Use N/A without a reason. | Validation fails. | `check-parity::na_requires_reason` |
| `pt_check_wired` | Inspect the gate manifest and guards wiring. | All three paths run the checker and its self-check. | `check-parity::gate_wiring_present` |
| `pt_combined_report` | Combine status changes to separate capabilities. | Both changes appear in the report without touching old snapshots. | `check-parity::report_self_check` |
| `pt_ci_report` | Check guards triggers, report invocation, checked SHA, and summary destination. | PR and master runs publish the local report. | `check-parity::report_wiring_present` |
