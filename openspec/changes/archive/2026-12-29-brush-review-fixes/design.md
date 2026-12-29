# Design: brush-review-fixes

- A bristle preset is written with the descriptor keys the `.abr` reader accepts,
  so authored and imported presets share one format and one reader.
- Moving brushes sorts the library by the group order from before the move, the
  same way renaming a group does.
- The recent section's name is changed when it is shown, not when it is imported,
  so native sets that already carry it are covered too.
