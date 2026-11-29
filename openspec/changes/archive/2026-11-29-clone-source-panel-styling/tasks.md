# Tasks

## 1. Regression coverage

- [x] 1.1 Write `tst_clone_source_overlay::themedDockSurface` to check the scroll, viewport and host surface in supported themes.
- [x] 1.2 Write `tst_clone_source_overlay::accessibleIconControls` to check distinct visible slot identities, names, tooltips, keyboard navigation and selected/focus appearance, including icon visibility and tint after live theme changes.
- [x] 1.3 Write `tst_clone_source_overlay::narrowPanelLayout` to check the dock and resulting viewport widths and reachable, legible, non-overlapping controls at the scaled normal dock minimum and short height, including enlarged font metrics or UI scale.
- [x] 1.4 Write `tst_clone_source_overlay::styledControlWiring` to exercise slot, offset, transform, reset, overlay and disabled frame behavior through the controller.

## 2. Presentation

- [ ] 2.1 Apply the shared theme surface to the scroll area, viewport and content; verify with `themedDockSurface`.
- [ ] 2.2 Replace oversized numbered/glyph controls with compact accessible theme-tinted icons and visible slot identities, retaining object names and state; register and document any original assets and verify with `accessibleIconControls`.
- [ ] 2.3 Arrange functional groups responsively while preserving existing bindings and disabled frame controls; verify with `narrowPanelLayout` and `styledControlWiring`.

## 3. Integration

- [ ] 3.1 After implementation is complete, build once within the repository CPU budget and run the focused Qt suite; fix and rebuild only if code changes.
- [ ] 3.2 Review ROADMAP.md and PARITY.md for coverage changes, validate OpenSpec and the test plan, and archive the change when ready to ship.
