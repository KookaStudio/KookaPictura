# Test plan

| Scenario | Steps | Expected | Coverage |
|---|---|---|---|
| `mirror_default` | Create the Pen and Shape option groups with defaults. | Mirror Off, position 0.5. | `tst_path_mirror::defaultsAreOffAndCentred` |
| `mirror_persist` | Set the Pen bar to Horizontal at 0.25; save and load the tool options JSON. | Horizontal at 0.25 again. | `tst_path_mirror::mirrorOptionsRoundTrip` |
| `axis_drawn` | Activate the Pen with Mirror Vertical on a 200×100 document. | The overlay's axis is x = 100, top to bottom. | `tst_path_mirror::axisIsDrawnAtTheCentre` |
| `axis_drag` | Press the axis's top grip at (100, 0) and drag to (50, 0). | Position 0.25; Work Path and history unchanged. | `tst_path_mirror::draggingTheAxisMovesIt` |
| `pen_preview` | With Mirror Vertical, place two Pen anchors left of the axis. | The preview has the reflected segment; the Work Path holds two anchors. | `tst_path_mirror::penPreviewsTheMirror` |
| `pen_snap` | Place a Pen anchor at x = 103 with the axis at x = 100, 100 % zoom. | The anchor is at x = 100. | `tst_path_mirror::anchorSnapsOntoTheAxis` |
| `pen_join_closed` | Draw (100, 10), (60, 50), (100, 90) and press Enter. | One closed subpath of four anchors, symmetric. | `pictura-core::both_ends_on_the_axis_close_the_path`, `tst_path_mirror::halfOutlineClosesOnTheAxis` |
| `pen_join_open` | Mirror an open subpath (100, 10) → (60, 50) about x = 100. | One open subpath (140, 50), (100, 10), (60, 50). | `pictura-core::one_end_on_the_axis_joins_an_open_path` |
| `pen_copy` | Draw a triangle left of the axis and close it on its first anchor; Undo once. | Two closed subpaths, the second reflected; one Undo removes both the close and the mirror. | `pictura-core::a_closed_subpath_gains_a_mirrored_copy`, `tst_path_mirror::closingAddsTheMirrorInOneStep` |
| `pen_handles` | Mirror a smooth subpath about a horizontal axis. | Anchors and handles reflected; same direction. | `pictura-core::mirrored_reflects_handles_and_keeps_direction` |
| `freeform_mirror` | Drag a Freeform Pen stroke left of the axis. | Stroke and reflection after one "Freeform Pen" state. | `tst_path_mirror::freeformStrokeIsMirrored` |
| `pen_finish_state` | In Path mode, draw an open subpath off the axis and switch to the Move tool; Undo. | Newest state "Mirror Path"; Undo leaves the drawn subpath alone. | `tst_path_mirror::toolSwitchRecordsMirrorPath` |
| `pen_resume` | Resume an open subpath from its end anchor with Mirror on; add an anchor; press Enter. | No mirrored subpath is added. | `tst_path_mirror::resumedSubpathIsNotMirrored` |
| `pen_off` | Mirror Off; draw an open subpath; press Enter. | Exactly the drawn subpath; no axis in the overlay. | `tst_path_mirror::mirrorOffDrawsNormally` |
| `shape_layer` | Rectangle (10, 10)–(40, 40), Shape mode, Mirror Vertical at x = 100. | One layer, two subpaths, the second at x 160–190, no live shape. | `tst_path_mirror::rectangleLandsWithItsMirror` |
| `shape_preview` | Drag a rectangle with Mirror Vertical, without releasing. | The preview covers both halves. | `tst_path_mirror::shapePreviewShowsTheMirror` |
| `shape_union` | Draw an ellipse crossing the axis, Shape mode, Mirror Vertical. | The overlap is filled in the composite. | `tst_path_mirror::overlappingShapeIsUnited` |
| `shape_pixels` | Draw a rectangle in Pixels mode with Mirror Horizontal. | Pixels painted in both the rectangle and its reflection. | `tst_path_mirror::pixelsModeFillsBothHalves` |
| `shape_off` | Draw a rectangle in Shape mode with Mirror Off. | One subpath, live shape kept. | `tst_path_mirror::mirrorOffLandsOneShape` |
| Axis appearance | Turn Mirror on with the Pen and a shape tool at several zooms; drag the axis. | The dashed axis reads clearly on light and dark images and follows the pointer. | manual: visual legibility of the dashed line can't be asserted offscreen |
