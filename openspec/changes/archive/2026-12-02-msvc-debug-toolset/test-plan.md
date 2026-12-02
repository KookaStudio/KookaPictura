# Test plan

| Scenario | Steps | Expected | Coverage |
|---|---|---|---|
| `dbg_live_linux` | On Linux, acquire a live reading and refresh twice. Feed samples with known tick and page units into the sampler. | Live process and platform data are present. CPU, job age and swap I/O agree with their input units. | `tst_debug_toolset::liveLinuxSourcesSupplyUnits`, `tst_debug_toolset::rateRowsWaitForSecondSample`, `tst_debug_toolset::parsesProcessRows`, `tst_debug_toolset::jobsComeFromNamedThreads`, `tst_debug_toolset::parsesMemoryAndSwap` |
| `dbg_no_linux_sources` | On a non-Linux host, enable the panel, provide timing and governor data and refresh twice. | Linux-only rows are unavailable. Resource history and heatmap remain empty. Portable diagnostics and platform identity are visible. | `tst_debug_toolset::platformWithoutProcKeepsPortableMetrics` |
| Windows release dry run | Inspect the release PR Windows job once it uses the fix. | The MSVC shell compiles, Qt deploys, both packages build, and the staged, portable and installed smoke checks pass. | manual: downstream GitHub Actions packaging and smoke results are reviewed on a Windows runner outside the Qt suite |
