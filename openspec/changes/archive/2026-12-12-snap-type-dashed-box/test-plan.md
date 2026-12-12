# Test plan

| Scenario | Steps | Expected | Coverage |
|---|---|---|---|
| `sg_type_dashed_box` | With Smart Guides shown, create a 120×80 paragraph box with "HH" at its top left. Reopen it and drag it so the dashed box centre is (98, 78). | Guides appear at x 100 and y 80, and the overlay's dashed box centre is (100, 80). | `tst_smart_guides::typeMoveDashedBox` |
| `snap_type_dashed_box` | Hide Smart Guides, show a vertical guide at 170, and drag a paragraph box so its dashed right edge is at 167. | The dashed box's right edge is at 170. | `tst_view_snap_tools::typeMoveDashedBox` |
| `snap_type_ink_box` | Hide Smart Guides, show a vertical guide, and drag a wide paragraph box so the ink box's right edge is 2 px short of the guide. | The committed layer's right content edge is on the guide (±1 px for anti-aliasing). | `tst_view_snap_tools::typeMoveInkBox` |
| `snap_type_nearest` | Call `snapTypeBoxes` (Snap To only) with vertical guides at 50 and 103: an ink box with left edge 47 (+3) and a dashed box with right edge 102 (+1); then the same ink box and a dashed box with right edge 106 (−3); then an empty dashed box. | The x adjustment is +1 (dashed nearer), then +3 (tie, ink wins), then +3 (ink alone); y is 0 throughout. | `tst_view_snap::typeBoxesNearestWins` |
