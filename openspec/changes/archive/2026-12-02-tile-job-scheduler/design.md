# Design

## Context

The Free Transform worker owns a staged document. Its tiled resampler fills
one destination strip at a time, then the plane builder packs that strip. A
strip is partitioned into disjoint row slices for Rayon. Each slice visits
fixed-size blocks left to right with one reusable scratch buffer. The
existing stage counts output rows across channels and planes.

## Goals / Non-Goals

**Goals:** Share the mechanics of running a bounded batch, honouring job
cancellation, and counting completed work. Preserve transform output and
memory bounds.

**Non-Goals:** Filter dispatch adoption and the filter-specific 100 ms
target belong to #945. The current Free Transform CPU resampler remains
the first consumer.

## Decisions

- Add a small render scheduler that takes a bounded parallel batch, its
  precomputed progress weight, and the optional parent job token. Check
  cancellation before dispatch and at task entry. Use Rayon's fallible
  traversal to stop issuing work after cancellation and join dispatched
  tasks before returning. The final cancellation check decides whether
  the completed batch contributes progress. A cancellation requested
  after that check can stop subsequent work while this batch still counts. The
  scheduler leaves stage allocation and final job completion to its caller.
- Pass each destination strip as one batch. Within a row task, check the
  same token before each existing spatial block. Keep scratch reuse,
  source-window splitting, and output indexing. Capture the token on the
  caller thread so stolen tasks share it.
- Carry cancellation through the fallible plane builder as a private
  resampling error. Preserve actual memory errors on the public selection
  transform API, whose no-result case can represent a cancelled resample.
  Layer transforms already refuse a failed resample before writing prepared
  data. The existing worker owns document and history publication.

## Risks / Trade-offs

- A worker already inside a block can finish that block. The check before
  the next block and the fallible batch result bound further resampling.
- Progress updates once a full strip completes. An aborted strip is
  discarded and its weight does not contribute to progress.
