# Test plan

| Scenario | Steps | Expected | Coverage |
|---|---|---|---|
| `tjs_progress` | Run weighted batches under one job stage and finish the operation. Record progress between calls. | The progress represents each completed batch once. Only the enclosing job reaches 1000. | `pictura-render::completed_batches_report_weight_once` |
| `tjs_cancel` | Dispatch a pre-cancelled batch. Then run a batch on a one-thread pool whose first task requests cancellation, and exercise a batch with two tasks already running after an earlier batch completes. | Pre-cancellation invokes no tasks. In-flight work joins, later tasks observe cancellation and the aborted batch adds no progress. Earlier batch progress remains. | `pictura-render::cancelled_batches_report_no_progress`, `pictura-render::cancelled_batch_joins_running_tasks` |
| `tjs_transform_cancel` | Transform a layer with a map that requests cancellation during sampling of the first of several blocks. Use a one-thread pool for deterministic ordering. | The first block may finish, sampling never enters another block, and layer geometry and pixels remain byte-for-byte unchanged. | `pictura-render::cancelled_transform_stops_after_the_current_block` |
| `tjs_transform_output` | Resample several strips under a job while recording permille and compare the completed plane against the dense reference. | Progress advances across strips and the resulting plane equals the dense reference. | `pictura-render::progress_climbs_while_tiles_spill` |
| `tjs_selection_cancel` | Apply an in-canvas selection resample with a pre-cancelled token. | The operation yields no mask and no memory error. The source mask is unchanged. | `pictura-render::cancelled_selection_resample_yields_no_mask` |
