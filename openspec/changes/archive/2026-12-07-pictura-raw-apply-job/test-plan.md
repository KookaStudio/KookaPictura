# Test plan

| Scenario | Steps | Expected | Coverage |
|---|---|---|---|
| `prj_parity` | For a smart object and a raster layer (data rows): build two identical 64 px documents; apply `Temp=20;Ex12=1.5` with `apply_pictura_raw_filter` on one; hold the document job 300 ms and call `start_pictura_raw_job` on the other; read `document_job_running` and the history count; `document_job_finish`. | Start returns true; job running and history unchanged right after it; after finish one "Pictura Raw" state; `image()` of both documents equal. | `tst_pictura_raw::jobMatchesSynchronousPixels` |
| `prj_progress` | Hold the job 700 ms; run `applyPicturaRaw` on a smart object while a 20 ms GUI timer counts and a driver watches for `jobProgress`. | Progress window seen; timer fired ≥ 10 times; returns true; one "Pictura Raw" state. | `tst_pictura_raw::applyShowsProgress` |
| `prj_cancel` | Hold the job 3 s; run `applyPicturaRaw` on a smart object; click Cancel in `jobProgress`. | Returns false; history count, `image()` and `layer_pictura_raw_settings` unchanged. | `tst_pictura_raw::cancelLeavesDocumentUnchanged` |
| `prj_refusal` | Call `start_pictura_raw_job` on a group. | Returns false; `document_job_pending` false; history unchanged. | `tst_pictura_raw::ineligibleTargetStartsNoJob` |
