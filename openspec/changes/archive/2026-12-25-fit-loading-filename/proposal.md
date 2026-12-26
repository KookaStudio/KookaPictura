## Why

When a filename wraps during document open, the loading card can clip both lines (#1720). Users need to read the name while following progress or cancelling the open.

## What Changes

- Fit the centered card to its content at the available width.
- Preserve the compact layout for single-line names and keep the progress controls visible.
- Exercise both layouts in the loading tab Qt suite.

## Capabilities

### New Capabilities

None.

### Modified Capabilities

- `document/document-lifecycle` gains a requirement for filename layout on the loading card.

## Impact

Only the Qt loading card, its placement in the document registry, and loading tab tests change. The open worker, cancellation, and dependencies stay unchanged.
