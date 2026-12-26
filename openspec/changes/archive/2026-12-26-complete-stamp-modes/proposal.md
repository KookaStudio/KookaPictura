## Why

Issue #552 covers two gaps in TOOL-28. Clone Stamp reads from the target even when another document owns the sampled slot. Pattern Stamp disables Impressionist.

## What Changes

- Sample the live donor only when its colour mode matches the target and use it for the preview.
- Enable persistent Impressionist pattern sampling with reproducible jitter.

## Capabilities

### Modified Capabilities

- `tools/clone-stamp-tool` limits zero-offset refusal to local cloning.
- `tools/pattern-stamp-tool` enables Impressionist.

## Impact

Qt stamp handlers and options, paint bridge, stroke replay and CPU pattern sampling. No dependencies.
