## ADDED Requirements

### Requirement: Live resource data is platform-aware

Pictura Metrics SHALL collect its live Linux process and machine counters from Linux procfs and sysfs. It SHALL preserve the native tick and page units for Linux calculations. On other platforms it SHALL show Linux-only counters as unavailable and leave their charts empty. The panel SHALL continue to show portable application diagnostics and platform identity.

#### Scenario: Linux continues to collect live resource data [dbg_live_linux]
- **WHEN** Pictura Metrics refreshes on Linux with procfs available
- **THEN** the panel uses the live process and system readings with native tick and page units

#### Scenario: Unavailable Linux readings leave portable diagnostics active [dbg_no_linux_sources]
- **WHEN** Pictura Metrics refreshes outside Linux
- **THEN** Linux-only readings show `n/a` and their history and CPU heatmap stay empty
- **AND** platform identity, Pictura timings and memory governor diagnostics remain available
