## MODIFIED Requirements

### Requirement: Live resource data is platform-aware

Pictura Metrics SHALL collect its live Linux process and machine counters from Linux procfs and sysfs. It SHALL preserve the native tick and page units for Linux calculations. On macOS it SHALL collect the same process and machine counters from Mach, `sysctl`, and `libproc`: process resident memory (anonymous and file-backed), CPU time and per-thread CPU time by thread name, thread count, page faults, disk I/O, open descriptors, system memory total, used and cached, swap used, total, location and I/O, per-CPU usage, and load average. On macOS the counters it has no source for (per-process swap, context switches, and the DRM process and system GPU rows) SHALL read `n/a`. On other platforms it SHALL show the live counters as unavailable and leave their charts empty. The panel SHALL continue to show portable application diagnostics and platform identity.

#### Scenario: Linux continues to collect live resource data [dbg_live_linux]
- **WHEN** Pictura Metrics refreshes on Linux with procfs available
- **THEN** the panel uses the live process and system readings with native tick and page units

#### Scenario: macOS collects live resource data [dbg_live_macos]
- **WHEN** Pictura Metrics refreshes twice on macOS
- **THEN** the RAM, CPU, threads, memory, swap, load and disk rows show numbers, the RAM and CPU histories and the CPU heatmap have samples
- **AND** the process swap, context-switch and GPU engine rows read `n/a`

#### Scenario: macOS counters convert to the sampler's readings [dbg_macos_convert]
- **WHEN** fixed macOS counters for two samples one second apart are converted and sampled
- **THEN** RAM, anonymous and file RSS, threads, system memory, swap, swap location, load, per-CPU usage, process CPU, thread-group CPU, faults and disk I/O equal the counter arithmetic
- **AND** process swap and context switches are marked unavailable

#### Scenario: Unavailable Linux readings leave portable diagnostics active [dbg_no_linux_sources]
- **WHEN** Pictura Metrics refreshes on a platform other than Linux and macOS
- **THEN** the live readings show `n/a` and their history and CPU heatmap stay empty
- **AND** platform identity, Pictura timings and memory governor diagnostics remain available
