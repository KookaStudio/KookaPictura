## Why

The published Filter Gallery opens a 1600×1200 Smart Object with an existing Gaussian Blur at 21.9% with Preview unavailable and text-only filter thumbnails. The canvas exceeds its sampling and staging admission. The thumbnails also use a one-time Gallery render that can fail without another attempt.

## What Changes

- Let Gallery thumbnails use already available display pixels when their exact source is unavailable. Retry from ordinary display readiness and completion of an admitted cold source.
- Show a bounded crop of the current document when a new Smart Filter candidate is unavailable and current display tiles cover the crop. Label the image as a fallback.
- Keep an explicit unavailable state for rejected re-edits and requests without safe display pixels.

## Capabilities

### Modified Capabilities

- `imaging/smart-filter-previews` gains requirements for the Gallery fallback and independent thumbnail readiness.

## Impact

This work follows the local cold-preview change at `1ae82be2`. It keeps #1701 and its verified launcher intact. The implementation uses the existing display cache, preview source worker and Qt timers. It preserves preview admission, filter order and re-edit prefix rules.
