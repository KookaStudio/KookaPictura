# Proposal

## Why

Issue #1934. Follow-up of #1101 (CPU backend, budget 50 ms per press). A Move
press at 100 % on a canvas-sized layer with a 20 px stroke effect takes 79 ms on
a 4000×4000 document (`move_gesture_profile`, release build). The moving image
is rendered over the view plus a quarter-view margin, and stroke rendering costs
about 9 ns/px there even when the clipped stroke paints no band at all.

## What Changes

- A stroke pass builds no pass when its matte is uniformly opaque over the
  build rect, because every stroke position then yields an empty band.
- A stroke pass is bounded to the non-zero matte support plus the stroke reach
  instead of the whole padded layer rect.
- A layer without masks skips the no-op mask pass in the stroke builder.

## Measured result

4000×4000, CPU, release build (`move_gesture_profile`):

| Press | Before | After |
|---|---|---|
| styled layer, 100 % (level 0) | 79 ms | 11.6 ms |
| styled moving pixels 2000² | 37 ms | 1.2 ms |

## Not in this change

The region-composite banded effect build stays with #1932. The quarter-view drag
margin is unchanged, so drags do not rebuild more often.

## Capabilities

### Modified Capabilities

- `tools/move-press-responsiveness`: a styled layer at 100 % is now inside the
  50 ms Move press budget.
