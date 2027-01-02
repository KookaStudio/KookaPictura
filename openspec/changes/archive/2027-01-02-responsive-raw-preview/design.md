# Design

## Context

The dialog renders a 512-pixel preview from a pending raw source or layer, a color target for grayscale and a visible crop from a finer pyramid level. The existing detail polling defers edits by 100 ms. Histogram and curve bins are computed on the GUI thread.

## Goals / Non-Goals

Keep input responsive through source switches, comparison and rapid edits. Retain the current coordinate system and final rendering. A shared application engine, intermediate stage cache and true tile processing are separate work.

## Decisions

Use source snapshots owned by worker handles, one replaceable pending request per stream and cooperative cancellation within development. Keep widgets and document access on the GUI thread. Poll completion using widget-owned timers. Apply results only to the matching source, settings and generation. Use a smaller preview while a drag is active and submit normal quality on release without an idle delay. Retain the last accepted frame until replacement. Keep independent comparison and pre-grayscale jobs. Deliver RGB and luminance bins with their coarse frame.

## Risks / Trade-offs

Separate comparison handles cost memory but keep references stable when settings change. Cancellation cannot interrupt every individual operation. Test event ordering and result identity without wall-clock performance gates.
