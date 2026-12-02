# Test plan

| Scenario | Steps | Expected | Coverage |
|---|---|---|---|
| `awa_auto_distortion` | Bend a straight scene line by a barrel polynomial; map through a Perspective lens with the same coefficients | Points map back within 1e-6 px; directions on one great circle | `pictura-filters::auto_distortion_round_trips_and_straightens` |
| `awa_auto_slots` | Build slots with Correction 3 and coefficients; then Fisheye with the same | Perspective with coefficients; Fisheye with none | `pictura-filters::auto_slots_build_perspective_with_distortion` |
| `awa_auto_opens` | Open on `metadata.psd` (ACME EXIF), then pick Perspective | Auto listed first and selected, lens rows hidden; shown after Perspective | `tst_adaptive_wide_angle::autoOpensOnAMatchingProfile` |
| `awa_auto_absent` | Open on an image with no EXIF | Only Fisheye, Perspective, Full Spherical | `tst_adaptive_wide_angle::opensWithControls` |
| `awa_auto_commit` | OK in Auto; reopen with the slots | Slot 0 = 3, profile id ≠ 0, c2 = −0.08 (the profile's k1); reopened on Auto | `tst_adaptive_wide_angle::autoCommitsItsProfile` |
| `awa_smart_record` | Encode a step with two resource lists, decode | Equal kind, slots, resources | `pictura-codec::step_resources_round_trip` |
| `awa_smart_record_compat` | Encode a step with no resources | No `Rsrc` key; decodes with empty resources | `pictura-codec::steps_without_resources_encode_as_before` |
| `awa_constraint_record` | Encode each orientation and a polygon; decode; decode malformed lists | Equal; malformed refused | `pictura-filters::constraint_records_round_trip` |
| `awa_smart_capable` | Ask `smart_capable` for each kind | AWA can; Liquify, VP, Lens Blur, Displace cannot | `pictura-filters::smart_capable_excludes_cs6_list` |
| `awa_smart_render` | Build a record for an AWA step with one constraint; decode; render | Holds the constraint; renders differently from the record without it | `pictura-render::awa_smart_record_carries_its_constraints` |
| `awa_smart_source` | Chain input at index 0 and at the end of a one-filter chain | Unfiltered source; filtered source | `pictura-render::smart_chain_input_applies_filters_below` |
| `awa_smart_apply` | Draw a constraint over a Smart Object, OK | One Smart Filter "Adaptive Wide Angle", one state, composite changed | `tst_adaptive_wide_angle::smartObjectAttachesASmartFilter` |
| `awa_smart_reopen` | Save as PSD, reopen, re-edit, OK | Workspace opens with the constraint; one Smart Filter after OK | `tst_adaptive_wide_angle::smartFilterSurvivesSaveAndReopen` |
| `awa_rotate_snap_rule` | Rotate to 30°; snap 30°, 60°, 170° | Fixed 30°; Horizontal, Vertical, Horizontal | `pictura-app::rotation_fixes_and_snaps` |
| `awa_rotate_handles` | Select a line, drag its second rotation handle a quarter turn | Fixed (green), chord angle within 2° | `tst_adaptive_wide_angle::rotationHandleFixesTheAngle` |
| `awa_rotate_snap` | Hold S, drag a rotation handle near vertical | Vertical (magenta) | `tst_adaptive_wide_angle::sDragSnapsToAxis` |
| `awa_constraint_file` | Write a set with each orientation and a polygon; parse | Equal set | `pictura-filters::constraint_file_round_trips` |
| `awa_constraint_file_refused` | Parse headerless, unknown word, odd count, point past 1 | Each refused | `pictura-filters::constraint_file_refuses_malformed` |
| `awa_save_load` | Draw two, save, delete, load; load a malformed file | Both items offered; two restored with states; malformed leaves them | `tst_adaptive_wide_angle::saveAndLoadConstraints` |
| `awa_save_load_dialogs` | Answer the app's save dialog with a suffix-less name; remove; answer the open dialog | `.pwac` filter first in both; file written with `.pwac`; constraint restored | `tst_adaptive_wide_angle::flyoutUsesTheAppFileDialogs` |
| `awa_detail_constraints` | Hover a cyan constraint with Show Constraints on, then off | Cyan pixels, then none | `tst_adaptive_wide_angle::detailDrawsConstraints` |
| Auto against a real lens | Open a photo from a lens with a lensfun profile; compare Auto with Lens Correction's profile correction | Comparable straightening of the lens's barrel | manual: needs a real photo and a system lensfun database; the bundled profile is synthetic |
| Rotation handle feel | Rotate constraints by their handles at several zooms | Handles easy to grab; circle and green line read clearly | manual: hit comfort and look are not observable offscreen |
| Save/Load dialogs | Use the fly-out's Save and Load with the native file dialogs | Files are written and read; `.pwac` filter offered | manual: native file dialogs cannot be driven offscreen; the suite calls the file paths directly |
