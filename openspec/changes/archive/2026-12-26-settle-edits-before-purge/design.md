## Decisions

Use the same synchronous settlement as undo and snapshot capture in the per-view state purge. Finishing a transform can itself queue a composite, so settle that composite too. The worker ignores superseded results by generation. No tab activation is needed.

## Risks

A purge can block while a pending edit finishes. This preserves the committed pixels and the correct history anchor.
