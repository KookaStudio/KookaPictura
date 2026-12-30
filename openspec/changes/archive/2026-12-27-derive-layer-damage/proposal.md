## Why

Layer changes duplicate invalidation decisions and some still rebuild the entire picture (#1095).

## What Changes

Let the app edit transaction resolve named layers, including the previous reach when geometry changes. Keep document-wide fallbacks and measure type preview cost.

## Capabilities

### New Capabilities

- `document/layer-edit-damage` covers named edits and live previews.

## Impact

Rust app bridge only. No new dependencies or user-facing feature changes.
