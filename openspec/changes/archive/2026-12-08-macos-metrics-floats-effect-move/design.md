# Design

## Context

- `readDebugSources()` (`debug_toolset.cpp`) returns raw procfs/sysfs text in
  a `DebugReadings`; `DebugSampler::sample` parses that text into a
  `DebugSnapshot`. Outside Linux it returns `std::nullopt` and the panel shows
  every live row as `n/a`.
- `DocumentFloatWindow` is `Qt::Tool | Qt::FramelessWindowHint`, parented to
  the frame. Qt's Cocoa plugin gives a `Qt::Tool` window the floating window
  level (`NSFloatingWindowLevel`) and sets it to hide on deactivation unless
  the widget has `Qt::WA_MacAlwaysShowToolWindow`.
- `move_reach` (`impl_transform/mod.rs`) gives a pixel layer with effects its
  `layer.rect`; `translate_layer` covers for it with `Edit::Full`, but the drag
  commit (`commit_move`) uses the union rect as region damage.

## Decisions

### D1 macOS readings are written in the procfs text the sampler parses

The sampler stays one code path. A new `debug_toolset_macos.cpp` holds:

- `MacCounters`, a plain struct of the numbers macOS reports, and
  `macReadings(const MacCounters&)`, a pure function that writes them into a
  `DebugReadings` in procfs layout (`VmRSS:`/`RssAnon:`/`RssFile:`/`Threads:`
  status lines in kB, a `/proc/self/stat`-shaped line carrying CPU ticks and
  fault counts, `MemTotal:`… meminfo lines, `pswpin`/`pswpout` vmstat lines,
  `cpuN user nice system idle` lines, a loadavg line, `read_bytes:` /
  `write_bytes:` io lines, and one task stat per thread with its name and
  first-seen time). It compiles on every platform, so the conversion is tested
  on Linux CI as well.
- `readMacCounters()`, under `Q_OS_MACOS`, fills `MacCounters` from
  `task_info(TASK_VM_INFO)` (resident, internal = anonymous, external =
  file-backed), `getrusage(RUSAGE_SELF)` (CPU time, faults),
  `task_threads` + `thread_info` (per-thread CPU, `THREAD_EXTENDED_INFO`
  name, `THREAD_IDENTIFIER_INFO` id), `host_statistics64(HOST_VM_INFO64)`,
  `sysctl` (`hw.memsize`, `vm.swapusage`, `vm.swapfileprefix`),
  `host_processor_info(PROCESSOR_CPU_LOAD_INFO)`, `getloadavg`,
  `proc_pid_rusage(RUSAGE_INFO_V2)` (disk bytes) and
  `proc_pidinfo(PROC_PIDLISTFDS)`.

Units: CPU time is microseconds, so `clockTicksPerSecond` is 1e6; per-CPU
loads stay in Mach ticks (ratios only); `pageBytes` is `vm_page_size`.

System "used" memory follows Activity Monitor: app memory (internal −
purgeable) + wired + compressed pages; "cached" is file-backed (external)
pages; available is total − used.

`ponytail:` macOS exposes no thread start time, so a job's age is measured from
the first refresh that saw its thread (at most one 2 s interval late); the
reader keeps a small map of thread id → first-seen time, pruned to live
threads, and keeps nothing while the toolset is off because it is only called
by the panel's refresh.

### D2 Per-row availability

`DebugSnapshot` gains `processSwapKnown` and `contextSwitchesKnown`, set when
the status text carries `VmSwap:` / a task status carries
`voluntary_ctxt_switches:`. The panel shows `n/a` for those rows when false.
The panel's `hasLinuxReadings` argument becomes `hasLiveReadings`.

### D3 macOS float: normal level, child of the frame, shown on deactivate

`DocumentFloatWindow` keeps `Qt::Tool | Qt::FramelessWindowHint` (the spec's
tool window, transient for the frame). On macOS it sets
`Qt::WA_MacAlwaysShowToolWindow`, and after each show (deferred to the next
event-loop turn, once Qt has ordered the native window in) calls
`attachAsNormalChild(float, frame)` from a new `native_window_macos.cpp`. That
file calls AppKit through the Objective-C runtime (`objc_msgSend`) from plain
C++, so the build needs no Objective-C++ language support:

- `[floatWindow setLevel:NSNormalWindowLevel]`
- `[frameWindow addChildWindow:floatWindow ordered:NSWindowAbove]` unless it is
  already the parent.

A child window is ordered just above its parent and moves to the front with
it, so the float stays above the frame (as the spec requires), comes back with
the frame on reactivation, and a dialog, which is a separate normal-level
window ordered to the front, opens above both. The call is a no-op unless the
platform plugin is `cocoa` (offscreen tests). The probes `level`,
`hidesOnDeactivate` and `parentIs` serve the test.

Child windows also follow their parent when the frame is dragged. CS6's
floating documents stay in place when the Application Frame moves; this is
accepted (`ponytail:`) as the cost of AppKit's ordering, and is noted in the
PR.

### D4 Effect-carrying layers damage their painted bounds

`move_reach` returns `pictura_render::damage::content_influence(doc, path)`
for a layer with effects before falling back to `layer.rect`, the same reach
the shape branch already uses. The reach includes the effect pad and the
clipped run, or the canvas when the effects force it. `translate_layer` keeps
its `Edit::Full` fallback: it is correct, and narrowing it is not part of this
fix.
