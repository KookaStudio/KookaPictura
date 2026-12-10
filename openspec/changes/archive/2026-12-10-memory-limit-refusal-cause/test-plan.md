# Test plan

| Scenario | Steps | Expected | Coverage |
|---|---|---|---|
| `mlr_limit_kind` | `limit_of` for a 10 GiB host at 5 % with 256 MiB RSS and 8 GiB available; the same with 100 MiB available; a 200 MiB cgroup; an empty reading | `Usage`, `Host`, `Cgroup`, `None` | `pictura-core::the_binding_limit_is_reported` |
| `mlr_status_limit` | Write the status JSON for a status whose limit is `Usage` | It carries `"limit":"usage"` | `pictura-app::the_status_json_writes_null_for_unknown_values` |
| `mlr_names_setting` | Set Memory Usage to 5 %, pin 10 GiB total / 256 MiB RSS / 8 GiB available; refuse a fill, a Move, an Image Size and an Add Layer; read each message | Each names Memory Usage, "5 %" and Edit > Preferences > Performance; none says "free memory" | `tst_memory_governor::refusalNamesMemoryUsageLimit` |
| `mlr_host_wording` | Pin no available memory; refuse a Move | The message says not enough memory and has no "Memory Usage" | `tst_memory_governor::refusalNamesMemoryUsageLimit` |
| `mlr_control` | Under the 5 % pin, send `layer_op add` | Error `refused`, message names the Memory Usage limit | `tst_memory_governor::refusalNamesMemoryUsageLimit` |
