# Design

## Context

The float worker owns the editor until the dialog polls its result. The preview scheduler operates on independent snapshots.

## Decisions

Finish the old gesture before a shortcut transfers ownership. Retain ordered document-space inputs with explicit press and release boundaries. A follow-up press can itself require a worker, so pause replay until it returns. A double-click selects a plane independently of a released drag. Keep Brush and Stamp refreshes pixel-only. Allow the normal dirty-region request to supersede the old preview only when needed.

## Risks

The pending queue can grow during slow operations. Drain one event per turn, ignore hover after release, and clear the queue on cancellation. Existing snapshot checks reject stale previews.
