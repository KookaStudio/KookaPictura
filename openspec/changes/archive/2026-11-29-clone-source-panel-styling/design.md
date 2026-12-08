# Design

## Context

`CloneSourcePanel` already connects five exclusive slots, offset and transform fields, disabled frame controls and overlay options to the controller. Its scroll area currently inherits a field-colored viewport; `theme.cpp` solves the same mismatch for Adjustments by applying the shared surface to scroll area, viewport and content host. The supplied screenshot establishes functional grouping only, not artwork or pixel geometry.

## Goals / Non-Goals

**Goals:** Keep the panel recognizably Pictura-native, usable at narrow dock sizes, accessible by keyboard and assistive technology, and behaviorally equivalent to the existing controller.

**Non-Goals:** Change clone sampling, preview rendering, session state, frame support, or claim pixel-exact CS6 appearance.

## Decisions

- Name the scroll area, viewport and content host and apply the existing theme surface token to all three, following the Adjustments pattern. Avoid fixed colors or a local stylesheet that bypasses theme changes.
- Use compact source icon buttons with visible slot identities (such as numbered badges or distinct artwork), distinct accessible names and tooltips for slots 1–5. Retain exclusive selection, object names, keyboard operation, and theme-provided checked/focus treatment. Use existing the previous outline set icons where suitable or original the previous outline set-like SVGs through the existing theme-tinted icon path; register any new resources and provenance in `assets/pictura.qrc`, `the archived icon source map`, and `assets/PROVENANCE.md` as applicable. Avoid Unicode glyphs whose appearance varies with fonts.
- Arrange source selection, offset and transform, disabled frame controls, then overlay options as distinct groups. Keep associated labels and controls together. At narrow widths use a responsive reflow or scrolling that keeps every control reachable and prevents overlap or clipped controls; retain vertical scrolling at short heights. Use existing Qt layouts and metrics rather than screenshot coordinates.
- Preserve existing object names, controller connections, values, enablement, and per-slot state. Retain the current accessible numeric labels and provide explicit accessible names for icon-only actions. Test interaction against actual controller state, not just widget presence.

## Risks / Trade-offs

- [Theme or palette changes expose a seam] → Exercise all supported theme variants and compare rendered surface samples for the scroll, viewport and host; switch themes with the panel open and check source and transform icons and their selected and focus states remain visible and appropriately tinted.
- [Compact layout clips controls at narrow sizes or high font metrics] → Test at the scaled normal dock minimum (`PanelColumn::minNormalWidth()`), with a short viewport and enlarged font or UI scale; assert the dock width and resulting viewport width and keyboard reachability, and scroll where needed instead of forcing the dock wider.
- [Rearrangement disconnects controls or changes state] → Exercise slot switching, offsets, linked and independent scaling, flips, reset, overlay settings and disabled frame controls in Qt tests.
- [New art has unclear provenance] → Prefer existing assets; register and document any original assets under repository policy.
