# Tasks

## 1. Planned Qt coverage

- [x] 1.1 Write the six `tst_eyedropper` cases and seven `tst_info_panel` cases named in `test-plan.md`, with assertions for each scenario.

## 2. Temporary Eyedropper outline

- [x] 2.1 Align outline visibility with eligible hover, held sampling, other-button releases, focus/pointer/canvas/tool lifecycle, and existing gesture precedence; cover with the six planned `temporaryOutline*` cases, including focus-loss cancellation and captured drag across pointer leave.

## 3. Sampler cells

- [x] 3.1 Replace the combined sampler label with responsive ordered cells bound to marker positions and document refresh; cover live marker dragging and other updates with `samplerCellsLayout`, `samplerCellsStable`, `samplerCellsUpdate`, and `samplerCellOutside`.
- [x] 3.2 Add per-cell menus and independent session-scoped slot modes and depth using supported conversions, fallback formatting and native HDR where available; cover with `samplerCellsModes`, `samplerCellsDepth`, and `samplerCellsSettings`.

## 4. Integration

- [x] 4.1 Review and update ROADMAP.md and PARITY.md as appropriate for feature coverage.
- [ ] 4.2 Execute the planned Qt cases and appropriate project gates; leave this unchecked until execution is authorized and performed.
