## Why

Issue #280 tracks repeated panel binding and independent document observers.
The shell and individual widgets can both rebuild the same content for one edit.

## What Changes

- Give document panels one binding and refresh contract, with a single ordered list in PanelHost.
- Route changes from the frame through the host, coalescing requests and retaining the post-stroke presentation path.
- Keep direct refresh calls immediate and preserve panel-specific binding and selection semantics.

## Capabilities

### New Capabilities

None.

### Modified Capabilities

- `ui/panel-refresh-lifecycle` gains requirements for shared dispatch and consuming queued work.

## Impact

Qt shell, document panels and Qt Test only. No engine protocol, dependencies, layout or feature coverage changes.
