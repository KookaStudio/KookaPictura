| Scenario | Steps | Expected result | Coverage |
|---|---|---|---|
| Purge Undo keeps restore points | Add a snapshot and edit, then invoke Undo from Purge | One current state and the named snapshot remain | `tst_edit_clipboard::purgeCommands` |
| `purge_histories` | Copy from a document, edit two documents, create snapshots, step back and invoke Histories | Both images, snapshots, active tab and clipboard survive without undo or redo | `tst_edit_clipboard::purgeCommands` |
| `purge_all` | Repeat edits in both documents and invoke All after copying | Both histories collapse, snapshots and images survive, both clipboard copies clear | `tst_edit_clipboard::purgeCommands` |
| `hts_purge` | Paint across a snapshot, purge the states and recount | Only the snapshot tile remains, with no undo or redo | `pictura-app::purge_releases_history_tiles` |
| `purge_foreign` | Copy merged, replace the system image externally, then invoke All | The application copy clears and the external image survives | `tst_edit_clipboard::purgeCommands` |
