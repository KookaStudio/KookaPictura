# Tasks

## 1. Engine

- [x] 1.1 Extract `embedded_source_payload` from `convert_to_smart_object`; add `raster_smart_object_payload` and `place_embedded_raster` in `smart_object_place.rs`.
- [x] 1.2 Test `placed_raster_matches_the_released_proxy`.

## 2. Bridge

- [x] 2.1 Share one place routine between `place_image`, `place_smart_object` and the new `start_place_job` document job.
- [x] 2.2 Declare `start_place_job` in the document-job bridge.

## 3. Shell

- [x] 3.1 `placeDocuments` runs each raster/PSD placement through `runCancellableJob`; Cancel skips and asks to continue.
- [x] 3.2 `FileDropRouter` defers a canvas drop to `placeDocuments`.
- [x] 3.3 Move the canvas-drop parts of `lpr_file_drop` and `lpr_free_transform` out of the self-test.

## 4. Tests and trackers

- [x] 4.1 Add `tst_drop_place` per the test plan.
- [x] 4.2 Review `ROADMAP.md` and `PARITY.md`.
