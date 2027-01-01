## Decision

`showOpenAsDialog()` adds the `*` pattern to each filter it passes to the dialog. `openAsFileFilters()` keeps the format names that `openAsPath()` indexes. Both lists have the same order, so the chosen filter still maps to its format by position.

A separate `All files (*)` entry would not work: the type list is also the decoder choice, so that entry would name no decoder.

The patterns travel in the filter string, so the built-in dialog and the desktop portal's dialog both receive them.

Decoding needs no change. `startOpenAsPath()` checks the file's content against the chosen type and never reads the extension.
