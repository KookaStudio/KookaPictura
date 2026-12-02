## Why

Filter Gallery and the Shear pane can preview an eligible Smart Object chain when its original pixels are in the source cache. After that decoded source is evicted, the same small embedded document can show Preview unavailable until other work warms the cache.

## What Changes

- Prepare an eligible cold embedded PSD or PSB source on a worker under bounded decode and staging budgets.
- Reuse the prepared source for subsequent controls and re-edits within the preview. Keep the existing filter order, mask, detached composite and sampling limits.
- Clear stale candidate images during preparation and use the existing unavailable behavior for a failed or inadmissible decode.
- Discard prepared sources as targets or dialogs change.

## Capabilities

### Modified Capabilities

- `imaging/smart-filter-previews` admits eligible cold decoded sources under the existing preview budget.

## Impact

Stacked on #1701 at `aaf3826a902d52bd3aa60bd4073f5c04ee2fae4e`. That PR and its verified launcher remain untouched. This follow-up affects the preview worker, existing PSD decoder, detached filter staging and the two Qt preview dialogs. Stack modes, missing stored merged images and nonfaithful compositing continue to use fallback. Reduced Shear remains subject to the existing approximation policy.
