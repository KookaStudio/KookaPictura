## Context

The project contract in `docs/02-ui-ux/panels/history-panel.md`, `docs/01-architecture/undo-history.md` and `docs/10-workflow-io/scratch-disks-and-memory.md` specifies all open documents and release of unpinned state memory. The snapshot rule comes from that contract and #1269.

- [Adobe Photoshop CS6 Help](https://help.adobe.com/archive/en/photoshop/cs6/photoshop_reference.pdf), “Delete one or more image states”, is the CS6 source cited by the panel contract.
- [Adobe performance guidance](https://helpx.adobe.com/photoshop/desktop/troubleshoot/performance-stability-issues/fine-tune-photoshop-features-for-performance.html) documents the separate cache scopes, All and irreversibility.

## Decisions

Traverse the frame's document views directly so purging does not activate tabs. Call the existing state-only purge on each view. It emits changed, preserves snapshots and collapses history to a single current anchor outside the edit command bus. Keep the panel's separate Alt-clear operation intact. Reuse Clipboard's ownership check for All to protect another application's clipboard.

## Risks

Snapshot tiles may still be shared with old states, so zero retained bytes is only expected after the last owner releases them. Compare the incremental census to a recount. Exercise both undo and redo with inactive and active views in Qt.
