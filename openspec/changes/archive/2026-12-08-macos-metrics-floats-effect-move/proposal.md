# Proposal: macos-metrics-floats-effect-move

## Why

Issue #1778 reports four faults found on an Apple-silicon Mac:

1. Help ▸ Developer ▸ Pictura Metrics shows no live stats. The collector reads
   only Linux procfs; outside Linux every process and machine counter reads
   `n/a`, as the debug-toolset spec currently requires. Pictura ships a macOS
   DMG, so the panel is blind on a supported platform.
2. With a floating document, switching to another application and back shows
   the floating image but not the rest of Pictura.
3. With a floating document, Layer ▸ Layer Style opens its dialog behind the
   floating image.
4. Dragging a layer that has a drop shadow with the Move tool leaves a ghost of
   the shadow at every position it passed through.

Faults 2 and 3 share one cause: Qt maps a `Qt::Tool` top-level to a macOS panel
at the floating window level that hides whenever the application deactivates.
The floating document therefore sits above every normal window, dialogs
included, and is the only window macOS restores on reactivation.

Fault 4 is platform-independent: the Move commit damages a pixel layer with
effects by its layer rect, which leaves out the shadow's offset and blur, so
the shadow's old pixels are never recomposited. The keyboard nudge hides the
same fault by recompositing the whole canvas.

## What Changes

- Pictura Metrics collects live process and machine counters on macOS from
  Mach, `sysctl`, and `libproc`, and shows them in the same rows and charts as
  on Linux. Counters macOS has no source for (per-process swap, context
  switches, the DRM GPU rows) read `n/a`.
- On macOS a floating document window sits at the normal window level as a
  child window of the application frame, and does not hide when the
  application deactivates. It stays above the frame, below dialogs, and comes
  back with the frame.
- A Move commit of a layer with effects damages the layer's painted bounds (its
  rect with its effect reach and clipped run) before and after the move.

## Capabilities

### New Capabilities

None.

### Modified Capabilities

- `ui/debug-toolset`: "Live resource data is platform-aware" adds macOS
  collection.
- `document/document-windows`: "Floating document window" adds the macOS window
  level and deactivation behavior.
- `tools/move-memory-bounds`: "A Move works at the size of what it moves" adds
  the damage of a layer with effects.

## Impact

- `crates/pictura-app/cpp`: new `debug_toolset_macos.{h,cpp}` (pure
  conversion of macOS counters to the sampler's text readings, plus the
  `Q_OS_MACOS` reader), `debug_toolset.{h,cpp}` (availability flags,
  macOS dispatch), `debug_toolset_panel.cpp` (per-row `n/a`), new
  `native_window_macos.{h,cpp}` (Objective-C runtime calls from C++), and
  `document_float_window.cpp`.
- `crates/pictura-app/src/cxxqt_object/impl_transform/mod.rs`: `move_reach`.
- `cmake/sources/*.cmake`: the new sources.
- No new dependencies: Mach, `sysctl`, `libproc`, and the Objective-C runtime
  are part of macOS's `libSystem`/`libobjc`, which Qt already links.
