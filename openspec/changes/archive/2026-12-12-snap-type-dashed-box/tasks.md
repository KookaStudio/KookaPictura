# Tasks

## 1. Snap

- [x] 1.1 `snapTypeBoxes` in `snap.h`/`snap.cpp`: snap each box, then pick the nearer box per axis, with the ink box winning a tie
- [x] 1.2 The Type tool's text move snaps the ink box and the dashed box through Smart Guides and Snap To
- [x] 1.3 Add the `tools/smart-guides` requirement

## 2. Tests

- [x] 2.1 `tst_view_snap::typeBoxesNearestWins`: the pure per-axis choice and the tie
- [x] 2.2 `tst_smart_guides::typeMoveDashedBox`: a Smart Guide snaps the dashed box centre
- [x] 2.3 `tst_view_snap_tools::typeMoveDashedBox` and `typeMoveInkBox`: a shown guide snaps either box
