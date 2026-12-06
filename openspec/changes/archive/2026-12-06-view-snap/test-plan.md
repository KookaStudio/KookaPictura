# Test plan

| Scenario | Steps | Expected | Coverage |
|---|---|---|---|
| `snap_defaults` | Start with a fresh state home, open a document, refresh the View menu. | Snap and the five Snap To targets are checkable and checked; `Shift+Ctrl+;` belongs to View > Snap only. | `tst_view_snap::cs6Defaults` |
| `snap_to_all_none` | Run Snap To > None, then Grid, then All. | None clears all five with Snap still on; Grid checks only Grid; All checks all five. | `tst_view_snap::allAndNone` |
| `snap_persists` | Turn Snap off, clear Slices, save and reload the session. | Loaded state: Snap off, Slices off, the rest on. | `tst_view_snap::statePersists` |
| `snap_needs_document` | Close every document and refresh the menu. | Snap and all Snap To commands are disabled. | `tst_view_snap::disabledWithoutDocument` |
| `snap_guide` | Collect targets with a shown vertical guide at 40; snap (36, 10) at 100 %. | (40, 10). | `tst_view_snap::pointSnapsToGuide` |
| `snap_grid_subdivision` | Show the grid every 40 px with 4 subdivisions; snap (21, 29). | (20, 30). | `tst_view_snap::gridSubdivisions` |
| `snap_hidden_target` | Grid target on, grid hidden; snap (21, 29). | Unchanged. | `tst_view_snap::hiddenTargetIgnored` |
| `snap_off` | Snap off with a shown guide at 40; snap (38, 10). | Unchanged. | `tst_view_snap::snapOffIgnored` |
| `snap_zoom_distance` | Guide at 40, zoom 200 %; snap x = 37 and x = 35. | 37 → 40; 35 unchanged. | `tst_view_snap::zoomDistance` |
| `snap_tie_order` | Guide at 40 and document edge at 44; snap x = 42. | 40. | `tst_view_snap::tieOrder` |
| `snap_layer_bounds` | Layer content x 50–90 in a 200 px document; snap 53, 87, 196. | 50, 90, 200. | `tst_view_snap::layerAndDocumentBounds` |
| `snap_box_offset` | Box x 10–40 dragged +25 with a guide at 64. | Offset 24 (right edge on the guide). | `tst_view_snap::boxOffsetNearestEdge` |
| `snap_marquee` | Guide at 40; drag a rectangular marquee (15, 15) → (37, 30). | Selection (15, 15)–(40, 30). | `tst_view_snap_tools::marquee` |
| `snap_marquee_off` | Same with Snap off. | Selection (15, 15)–(37, 30). | `tst_view_snap_tools::marqueeSnapOff` |
| `snap_crop` | Horizontal guide at 50; draw a crop box (10, 10) → (60, 47). | Pending crop bottom = 50. | `tst_view_snap_tools::crop` |
| `snap_crop_off` | Snap off; draw (10, 10) → (60, 197) in a 200 px tall document. | Pending crop bottom = 197. | `tst_view_snap_tools::cropSnapOff` |
| `snap_slice` | Guide at 40; draw a slice (15, 15) → (37, 30). | User slice x 15–40. | `tst_view_snap_tools::slice` |
| `snap_slice_select` | User slice x 10–30; Slice Select drags it +27 with a guide at 60. | Slice x 40–60. | `tst_view_snap_tools::sliceSelect` |
| `snap_shape` | Guide at 40; draw a rectangle shape (15, 15) → (37, 30). | Path spans x 15–40. | `tst_view_snap_tools::shape` |
| `snap_pen` | Guide at 40; Pen clicks (37, 20). | Anchor at (40, 20). | `tst_view_snap_tools::penAnchor` |
| `snap_path_component` | Component left edge 10; Path Selection drags +27 with a guide at 40. | Left edge 40. | `tst_view_snap_tools::pathComponent` |
| `snap_move_layer` | Smart Guides hidden; layer left edge 60 dragged −17 with a guide at 40. | Left edge 40. | `tst_view_snap_tools::moveLayer` |
| `snap_selection_move` | Selection left edge 10 dragged +27 with the marquee; guide at 40. | Selection left edge 40. | `tst_view_snap_tools::selectionMove` |
| `snap_transform_handle` | Free Transform right side handle at 60 dragged to 77; guide at 80. | Box right edge 80. | `tst_view_snap_tools::transformHandle` |
| `snap_transform_move` | Free Transform box left 20 dragged +17 from inside; guide at 40. | Box left edge 40. | `tst_view_snap_tools::transformMove` |
| `smart_guides_snap_off` | Snap off; Move a layer to two pixels short of the document centre. | Layer stays where dropped; no Smart Guide drawn. | `tst_view_snap_tools::smartGuidesSnapOff` |
| `smart_guides_compete` | Snap on; centre 3 px short of the document centre, left edge 1 px short of a guide. | Left edge on the guide; no vertical Smart Guide. | `tst_view_snap_tools::nearerTargetWins` |
| Drop a guide on the canvas | Drag from the top ruler to row 20. | Horizontal guide at 20; "New Guide"; undo removes it. | `tst_rulers_guides::dragGuideFromRuler` |
| `ruler_guide_snaps` | Grid every 24 px shown; drag from the left ruler to column 22. | Vertical guide at 24. | `tst_rulers_guides::rulerGuideSnaps` |
| Release off the canvas | Drag from the left ruler and release over the ruler. | No guide; no state. | `tst_rulers_guides::dragGuideFromRuler` |
| Move then delete | Drag a guide 30 → 45, then off the canvas. | Guide at 45 ("Move Guide"), then gone ("Delete Guide"). | `tst_rulers_guides::moveAndDeleteGuide` |
| `guide_drag_snaps` | Slices shown, user slice left edge 60; drag a vertical guide to column 57. | Guide at 60, "Move Guide". | `tst_rulers_guides::movedGuideSnaps` |
| Locked guides stay put | Lock Guides; press a guide with the Move tool. | Guide unchanged; no state. | `tst_rulers_guides::lockedGuides` |
| `ruler_origin_drag` | Drag the origin, pan, zoom, change units. | Rulers and readouts use the origin; history unchanged. | `tst_rulers_guides::originDrag` |
| `ruler_origin_snaps` | Snap on; release the origin 1 px off a vertical and a horizontal guide. | Origin at the intersection. | `tst_rulers_guides::originSnaps` |
| `ruler_origin_unsnapped` | Snap off; release the origin near a guide, grid line and slice edge. | Origin at the released point. | `tst_rulers_guides::originUnsnapped` |
| `ruler_origin_views` | Change one view's origin and select another. | Each view keeps its own origin. | `tst_rulers_guides::originViews` |
| Distort commits the dragged corner | Grab a Distort corner, move, commit. | Corner at start plus delta; one state. | `pictura-app::distort_corner_keeps_the_grab_offset`, `tst_transform_distort::cornerCommitUsesTheDelta` |
| `distort_grab_offset` | Press 3 px off the corner and drag 10 px. | The corner moves 10 px. | `pictura-app::distort_corner_keeps_the_grab_offset`, `tst_transform_distort::cornerKeepsTheGrabOffset` |
| `distort_convex` | Drag a corner across the opposite diagonal. | The quad stays convex. | `pictura-app::distort_corner_stops_before_the_box_folds`, `tst_transform_distort::cornerStopsBeforeFolding` |
| `distort_pivot` | Drag a Distort corner. | The pivot keeps its place within the box. | `pictura-app::distort_carries_the_reference_point`, `tst_transform_distort::pivotFollowsTheCorner` |
| `distort_guide_snap` | Snap on; drag a Distort corner within 8 px of shown guides. | The corner lands on the guides; lines show while dragging. | `tst_transform_distort::cornerSnapsToVisibleGuides` |
| `distort_guide_snap_off` | Snap off; same drag. | The corner lands at its proposed position. | `tst_transform_distort::cornerIgnoresGuidesWithSnapOff` |
| `distort_type` | Begin Distort on editable type. | No session; the document is unchanged. | `tst_transform_distort::distortIsRefusedForEditableType` |
| `perspective_corner` | Drag the top-right corner mostly right and commit. | Top corners spread symmetrically; one state. | `pictura-app::perspective_corner_spreads_its_edge`, `tst_transform_perspective::cornerSpreadsAndCommits` |
| `perspective_switch` | Drag a corner sideways, then vertically. | The vertical edge spreads; the horizontal edge returns. | `pictura-app::perspective_repicks_the_edge_mid_drag` |
| `perspective_tilted` | Drag a corner of a tilted box. | Both corners move along the tilted line. | `pictura-app::perspective_tilted_edge_spreads_along_itself` |
| `perspective_bowtie` | Drag a corner past its partner. | The crossed quad is kept. | `pictura-app::perspective_corners_cross_into_a_bowtie`, `tst_transform_perspective::cornersCrossIntoABowtie` |
| `perspective_edge` | Drag the top edge handle diagonally. | Only the top corners move, along the edge. | `pictura-app::perspective_edge_slides_only_its_edge`, `tst_transform_perspective::edgeSlidesOnlyItsEdge` |
| `perspective_pivot` | Drag a corner with the pivot centred. | The pivot equals the corner average. | `pictura-app::perspective_carries_the_pivot_bilinearly`, `tst_transform_perspective::pivotStaysAtTheCornerAverage` |
| `perspective_type` | Begin Perspective on editable type. | No session. | `tst_transform_perspective::perspectiveIsRefusedForEditableType` |
| `skew_corner` | Drag a Skew corner mostly along one edge. | Only that corner moves, along that edge. | `pictura-app::skew_corner_follows_its_dominant_edge`, `tst_transform_skew::cornerMovesAlongItsDominantEdge` |
| Skew slides one edge | Drag Skew top and left edges diagonally. | Each edge moves only along its axis. | `pictura-app::skew_edge_slides_along_itself`, `tst_transform_skew::edgeSlidesOnlyAlongItself` |
| `skew_alt` | Drag a Skew corner and edge with Alt. | The opposite corner/edge moves the other way. | `pictura-app::skew_alt_mirrors_the_opposite_corner_or_edge`, `tst_transform_skew::altMirrorsTheOppositeEdge`, `tst_transform_skew::altMirrorsTheOppositeCorner` |
| `skew_type` | Drag a Skew corner on editable type. | The quad stays a parallelogram. | `pictura-app::skew_keeps_editable_type_a_parallelogram`, `tst_type_tools::skewKeepsType` |
| `skew_convex` | Drag a Skew corner past the fold point. | The quad stays convex. | `pictura-app::skew_corner_stops_before_the_box_folds` |
| Escape cancels a projective mode exactly | Apply a projective gesture and cancel. | Document and history unchanged. | `tst_transform_options::applyCommitsCancelRestores` |
| A degenerate drag is refused | Drag a Perspective corner onto its partner; pass a non-finite point. | The last quad is kept. | `pictura-app::perspective_degenerate_quad_is_refused`, `pictura-app::degenerate_gesture_is_refused` |
| Snap feel against CS6 | Drag the marquee, crop and Move tool near guides, the grid and layer edges at 100 % and 300 %, beside CS6. | The snap distance and precedence feel comparable. | manual: CS6 does not document the snap distance or precedence, and there is no oracle to compare against |
| `sg_toggle` | Turn Show > Smart Guides off, drag near the document centre, then turn it on. | Snapping stops while off, resumes while on, and the session stores the choice. | `tst_smart_guides::smartGuidesToggle` |
| `sg_shortcut` | Read the Smart Guides and Snap shortcuts. | Smart Guides has none; `Shift+Ctrl+;` is View > Snap's. | `tst_smart_guides::smartGuidesToggle` |
| `sg_extras` | With Smart Guides on, turn Extras off, drag near the document centre, then turn Extras on. | No guide or snap while off, the checkmark stays checked, and snapping returns with Extras on. | `tst_view_menu::smartGuidesExtras`, `tst_smart_guides::smartGuidesToggle` |
