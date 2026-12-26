## Why

#1269 corrects Edit > Purge. Histories currently deletes named restore points on one tab while leaving its undo states intact. All also loses snapshots. The History panel and undo architecture documents call for reclaiming state storage across open documents while retaining snapshots.

## What Changes

- Clear the undo and redo states in every open document for Histories and All. Keep the current image and snapshots in each.
- Keep clipboard cleanup exclusive to All and Clipboard. Preserve existing behavior for Undo and the History panel.

## Capabilities

### Modified Capabilities

- `ui/edit-menu-commands` governs command scope and clipboard ownership.
- `document/history-tile-sharing` governs memory retained by snapshots.

## Impact

Qt command routing and regression tests change. The existing per-document state purge already implements the required storage behavior.
