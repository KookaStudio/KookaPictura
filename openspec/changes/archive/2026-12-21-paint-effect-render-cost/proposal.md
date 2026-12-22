# Proposal

## Why

Issue #1944 follow-up. Painting on a large document whose active layer carries a
Drop Shadow still triggers expensive full-document effect work and can switch
large documents back to synchronous tile builds while a stroke is live:

- A sub-region banded composite passed `effect_region = None`, so a tile or
  strip built the whole-layer effect pass instead of a pass bounded to its clip.
- `tiles_sync()` returned true whenever `painting()` was true, forcing
  synchronous tile builds on the GUI thread during a stroke even on large
  documents.
- The automatic histogram refresh started a `LevelSnapshotJob` even when no
  current finer level could fold the missing tiles. Its worker then fell back to
  compositing the document, repeatedly building full-document Drop Shadow passes
  (about 1.1 s each on a 13583×5417 document) while painting.

## What Changes

- Banded composites over a sub-region build transient effect passes bounded to
  the composite clip; only a whole-document composite uses the cached whole-layer
  pass.
- A live stroke no longer overrides the large-document asynchronous tile path.
- The histogram snapshot job only starts when a current finer pyramid level is
  fully cached and can fold the missing tiles; otherwise no job is started and
  no source-level effect composite runs. Small documents keep their synchronous
  snapshot path.
- Drop-shadow matte/mask/emit work skips absent masks and runs independent rows
  in parallel, reducing the cost of each bounded effect pass without changing
  pixels.

## Measured result

`profile-tools.py --image /tmp/shadow-sample.psd --scenarios brush-40 --moves 20`
on a 13583×5417 document with a Drop Shadow:

| Measurement | Before | After |
|---|---|---|
| `move_p50_ms` | 1923.94 (sync tile build) | 43.94 |
| `move_p95_ms` | 2348.24 | 128.13 |
| `move_max_ms` | 2348.24 | 159.19 |
| `total_ms` | 8045.54 | 1131.74 |
| `settle_ms` | — | 6.59 |
| `tiles_build_sync` | 7629.77 ms | not reported |

The full-document Drop Shadow pass was about 1.1 s; bounded tile/chunk passes
avoid that whole-document build and keep the painting path responsive.

## Capabilities

### Added Capabilities

- `compositing/banded-compositing`: sub-region banded composites bound layer
  effect passes to the composite clip.
- `compositing/tile-pyramid`: a live paint stroke does not force synchronous
  tile builds on a document whose tiles are built asynchronously.
- `ui/panel-refresh-responsiveness`: a large-document histogram refresh starts
  a snapshot job only when current cached tiles can fold the missing level.
