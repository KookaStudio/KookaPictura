# Test plan

| Scenario | Steps | Expected | Coverage |
|---|---|---|---|
| `mlr_limit_kind` | `limit_of` for a 10 GiB host at 5 % with 256 MiB RSS and 8 GiB available; the same with 100 MiB available; a 200 MiB cgroup; an empty reading | `Usage`, `Host`, `Cgroup`, `None` | `pictura-core::the_binding_limit_is_reported` |
| `mlr_status_limit` | Write the status JSON for a status whose limit is `Usage` | It carries `"limit":"usage"` | `pictura-app::the_status_json_writes_null_for_unknown_values` |
| `mlr_names_setting` | Set Memory Usage to 5 %, pin 10 GiB total / 256 MiB RSS / 8 GiB available; refuse a fill, a Move, an Image Size and an Add Layer; read each message | Each names Memory Usage, "5 %" and Edit > Preferences > Performance; none says "free memory"; the fill keeps "Make a smaller selection", the Image Size "Choose a smaller size" | `tst_memory_governor::refusalNamesMemoryUsageLimit` |
| `mlr_fits_raised` | At 5 % on that host, reserve 100 MiB, then 20 GiB, then record a refusal from another gate | Only the 100 MiB refusal reads as refused by the setting; clearing forgets it | `pictura-core::the_setting_refuses_only_what_a_higher_setting_would_admit` |
| `mlr_oversize` | Under the same pin, refuse an Image Size to 60000 × 60000; read the message. In the core, `setting_refuses` for 20 GiB | Host wording, no "Memory Usage"; `setting_refuses` is false | `tst_memory_governor::refusalNamesMemoryUsageLimit`, `pictura-core::the_setting_refuses_only_what_a_higher_setting_would_admit` |
| `mlr_host_wording` | Pin no available memory; refuse a Move | The message says not enough memory and has no "Memory Usage" | `tst_memory_governor::refusalNamesMemoryUsageLimit` |
| `mlr_control` | Under the 5 % pin, send `layer_op add` | Error `refused`, message names the Memory Usage limit | `tst_memory_governor::refusalNamesMemoryUsageLimit` |
