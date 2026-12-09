# Test Plan — macos-metrics-floats-effect-move

One row per scenario in the change's three spec deltas.

| Scenario | Steps | Expected | Coverage |
| --- | --- | --- | --- |
| `dbg_live_linux` | On Linux, acquire a live reading and refresh twice. Feed samples with known tick and page units into the sampler. | Live process and platform data are present. CPU, job age and swap I/O agree with their input units. | `tst_debug_toolset::liveLinuxSourcesSupplyUnits`, `tst_debug_toolset::rateRowsWaitForSecondSample`, `tst_debug_toolset::parsesProcessRows`, `tst_debug_toolset::jobsComeFromNamedThreads`, `tst_debug_toolset::parsesMemoryAndSwap` |
| `dbg_live_macos` | On macOS, enable the panel and refresh twice | RAM, CPU, threads, memory, swap, load and disk rows show numbers; RAM/CPU histories and heatmap have samples; process swap, ctx and GPU engine read `n/a` | `tst_debug_toolset::liveMacosSourcesFillRows` |
| `dbg_macos_convert` | Convert two fixed `MacCounters` one second apart and sample both | Every converted row equals the counter arithmetic; swap and ctx are marked unavailable | `tst_debug_toolset::macCountersConvertToReadings` |
| `dbg_no_linux_sources` | On a host that is neither Linux nor macOS, enable the panel, provide timing and governor data and refresh twice | Live rows are `n/a`; histories and heatmap empty; portable diagnostics visible | `tst_debug_toolset::platformWithoutProcKeepsPortableMetrics` |
| `dtw_float_header_label` | Modify a floating document | Header shows label and marker | `tst_document_float::floatHeaderShowsMarker` |
| `dtw_float_hosting` | Float with child mode forced, then without | Child overlay vs. a `Qt::Tool` top-level parented to the frame | `tst_document_float::floatHostingFollowsPlatform` |
| `dtw_float_toplevel_wayland` | Float under forced window drag, drag header to the strip | Top-level tool window; docks on drop | `tst_document_float::floatTopLevelUnderWayland` |
| `dtw_float_macos_level` | On macOS, float a document with the platform's hosting and show it | A normal `Qt::Window`; under `cocoa`, native level 0, does not hide on deactivate, and native parent is the frame's window | `tst_document_float::floatOnMacosIsNormalLevelChild` |
| `dtw_float_macos_dialog` | On a Mac, float a document, open Layer ▸ Layer Style | The dialog is above the floating window | manual: window stacking is decided by the macOS window server, which CTest's offscreen platform does not run; the level and parent it depends on are checked by `tst_document_float::floatOnMacosIsNormalLevelChild` |
| `dtw_float_macos_reactivate` | On a Mac, float a document, Cmd-Tab to another app and back | Frame and float both shown, float above the frame | manual: application activation needs a real macOS session and a second application |
| `dtw_float_close` | Close an unmodified floating document from its header | Window and document close | `tst_document_float::floatCloseClosesDocument` |
| `mmb_bounded_read` | Read a marked layer whole and over the mark box | Box read equals the crop | `pictura-app::a_bounded_buffer_is_the_crop_of_the_whole`, `pictura-app::reading_a_diverged_tiled_layer_builds_no_mirror` |
| `mmb_mark_move` | Fill a 40×40 mark on an 800×600 layer, move by (30, 20) | Moving image 40×40, damage ≤ 80×80 | `tst_damage_bounds::paintedMoveIsBoundedToTheMark` |
| `mmb_damage` | Translate the marked layer by (10, 30), and a solid 8×8 layer by (2, 0) | Damage (20, 70)–(71, 180); solid 0–10 | `pictura-app::a_move_damages_the_mark_before_and_after` |
| `mmb_effect_damage` | Move a 10×10 layer with a 12 px drop shadow by (20, 0) on a 64×40 canvas; patch only the damage into the old composite | Damage contains the painted bounds before and after; patched composite equals a full recomposite | `pictura-app::a_move_damages_a_drop_shadow_before_and_after` |

## Manual checks

- [ ] On a Mac with a floating document, open Layer ▸ Layer Style: the dialog
  is above the floating image.
- [ ] On a Mac with a floating document, switch to another application and
  back: the whole Pictura window shows, the floating document above it.
- [ ] On a Mac, drag a layer with a drop shadow around: no shadow ghosts
  remain.
