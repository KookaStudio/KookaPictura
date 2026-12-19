# Proposal

## Why

Healing Brush can use a different document from the one sampled into a Clone Source slot. It also ignores the slot's transform when the donor is a composite or another document.

## What Changes

- Associate each sampled slot with the open document in which either tool set its sample point.
- Use the selected slot's scale, rotation, and flip when the donor comes from a composite or another open document.

## Capabilities

### Modified Capabilities

- `tools/healing-brushes` defines the source identity and transform behavior for all sampled scopes.

## Impact

The change touches the shared Clone Source options, Healing Brush handler, and paint engine's donor sampling.
