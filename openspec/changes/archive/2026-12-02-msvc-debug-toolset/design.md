# Design

## Context

The #1367 Windows dry run compiles the shell with MSVC and stops while preprocessing `debug_toolset.cpp`. Gating the header alone would leave `getpid` and two `sysconf` calls reachable. The release configure sets `BUILD_TESTING=OFF`, so its log could not show the same dependency in `tst_debug_toolset.cpp`.

## Decisions

- Guard the Linux live collector and its headers using `Q_OS_LINUX`. Read the tick rate, page size and PID next to the Linux procfs and sysfs inputs. Carry those units in a reading so the sampler and parsers compile and run with fixtures on any host. Preserve the existing Linux conversion factors and fallback values.
- Represent an unsupported live collector by an empty optional reading. Keep Pictura Metrics enabled, report `n/a` for platform-dependent readings, and avoid adding blank measurements to history charts or the CPU heatmap. Continue to refresh Qt platform information, Pictura timing and memory governor diagnostics.
- Supply fixed tick and page values in fixture tests and keep Linux-only live assertions conditional on the target. Cover both the Linux acquisition path and the unavailable path explicitly.

## Verification

Run the existing Debug Toolset Qt suite and then use the Windows release dry run to confirm MSVC compilation, deployment, archive and installer creation, and the staged, portable and installed smoke checks. Native Windows metric collection is outside the issue scope.
