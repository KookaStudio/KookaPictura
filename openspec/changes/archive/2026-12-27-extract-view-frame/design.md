# Design

## Context

The canvas now uses a sparse tile pyramid. Rebuilding eagerly would violate the large-document memory contract.

## Goals / Non-Goals

Allow CPU tests to drive the same frame and inspect every level. Keep document writes, edit bounds policy and GPU scheduling with the session and adapter.

## Decisions

ViewFrame invalidates a generation on rebuild. It fills requested tiles lazily, using stored composite pixels only outside a live layer or mask stroke. The session supplies the live state and consumes the invalidations. Solo coverage is resolved by path and sampled into mask tiles on demand so no full plane survives an edit.

Qt owns the presentation boundary. [Qt image storage rules](https://doc.qt.io/qt-6/qimage.html) require borrowed buffers to outlive their image copies. [Qt thread affinity](https://doc.qt.io/qt-6/threads-qobject.html) also governs delivery to the view. Keep image conversion and worker callbacks in the adapter.

## Risks / Trade-offs

Tile repair rounds out to reduction boundaries. Account for the original clipped change separately to keep the canvas damage exact. Invalidate queued requests alongside the frame so stale worker results cannot land.
