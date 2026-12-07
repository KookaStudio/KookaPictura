# Tasks

- [x] Tests: `pictura-core` fit tests, `pictura-select` trace tests, `pictura-codec` clipping tests, and `tst_paths_panel_menu`.
- [x] Engine: `pictura_core::path::fit_closed` (Douglas-Peucker corners + Schneider cubic fit).
- [x] Engine: `pictura_select::trace_path` (contour → fit points → fitted subpaths).
- [x] Core: `Document.clipping_path` (`ClippingPath { name, flatness }`).
- [x] Codec: read and write resource 2999 from the designation; EPS `setflat`.
- [x] Bridge: `paths_make_work_path`, `paths_clipping_*`, rename/delete keep the designation in step.
- [x] C++: Make Work Path button + dialog, panel menu hook, Clipping Path dialog, Panel Options thumbnails, session field.
- [x] Trackers: PARITY.md P-PAN-04, ROADMAP.md, parity-gap register PAN-13; follow-up issue for TIFF clipping paths (#1761).
