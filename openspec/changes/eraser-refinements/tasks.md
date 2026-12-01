# Tasks

## 1. Tests first

- [x] 1.1 Add engine tests `background_edge_extracts_sampled_colour` and `background_edge_respects_protection_and_bounds`, and `background_extraction_respects_selection` covering mixture and protection cases in the plan.
- [x] 1.2 Add engine tests `background_size_tracks_pose`, `background_tolerance_tracks_pose`, and `background_pose_defaults`, and `background_controls_reach_stroke_dabs` covering pressure, wheel, independent controls and mouse fallback.
- [x] 1.3 Add Qt tests `tst_tool_commit::tabletOptions`, `tabletWheelDab`, `magicBackground`, `magicNoopAndCancel`, and `tst_pointer_pressure::tabletWheelEvent` covering options and both transaction paths; preserve existing locked-layer engine test.

## 2. Implementation

- [ ] 2.1 Implement bounded, selection-aware background edge extraction; verify the planned extraction tests.
- [ ] 2.2 Wire independent size and tolerance menus and pose values through the Qt options, bridge, stroke and dabs; verify planned pose and options tests.
- [ ] 2.3 Preserve or repair atomic Magic Eraser conversion where the planned transaction tests demonstrate a gap.

## 3. Integration

- [ ] 3.1 Review ROADMAP.md and PARITY.md and update coverage and issue links for shipped behavior.
- [ ] 3.2 Complete the scenario checks and project gates when authorized; archive this change after review.
