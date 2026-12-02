# Proposal

## Why

Document mode, channel depth and edition restrict Photoshop operations, but
several entry points still offer or execute operations outside those limits.
This can silently apply an operation under the wrong assumptions or reduce
precision. Issue #490 tracks the cross-cutting availability gap.

## What Changes

- Enforce the documented availability rules for filters, adjustments, tools,
  selections, blend modes and healing at their UI and execution entry points.
- Recompute availability when the active document, mode, depth or edition
  changes; refuse unsupported operations without altering document or history.
- Preserve the existing gates and stored settings; do not invent operations or
  restrictions where the contract explicitly leaves the behaviour unresolved.

## Capabilities

### New Capabilities

- `document/operation-availability`: document-dependent availability and
  consistent rejection across operation entry points.

### Modified Capabilities

- `imaging/filter-app-ui`: apply the documented filter restrictions to the
  existing unconditional enablement requirements.
- `imaging/filter-gallery`: reconcile gallery enablement with the 8-bit limit.

## Impact

The document-aware operation dispatch, Qt menus, dialogs and tool controls,
filter and adjustment bridges, selection commands and tests are affected. No
new dependency is anticipated. The full rules and entry points require an
audit against the long-form contract and existing shipped gates.
