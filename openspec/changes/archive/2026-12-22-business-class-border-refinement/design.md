# Design

## Context

`theme.cpp` drives all widget borders through named tokens. Business Class
currently maps `border` and `border-subtle` to gold, so disabled controls
(which use `border`), panel tabs (which use `border`), and panel/tools columns
(which use `border-subtle`) all pick up yellow outlines. Changing `border` or
`border-subtle` globally would also remove the intended yellow section borders
or change the other families.

## Decisions

**D1 — Three explicit border tokens with fallbacks.** Add optional
`borderColumn`, `borderTab`, and `borderDisabled` fields to `Ramp`, exposed as
`border-column`, `border-tab`, and `border-disabled`. When a family leaves the
field invalid, the token resolves to the existing `borderSubtle` or `border`
value; Dark, Light, Midnight, and Sand therefore keep their current resolved
stylesheets.

**D2 — Business Class neutral values.** Set Business Class's level-1 values to
neutral charcoal `#3f4247` for `border-column` and `border-tab`, and neutral
gray `#4a4d52` for `border-disabled`. They shade with the brightness level like
the other border tokens, staying neutral at every level.

**D3 — Stylesheet wiring.** Use `${border-column}` in
`QWidget#panelColumnContainer` and `QWidget#toolsColumn`, `${border-tab}` in
`QTabBar#panelTabBar::tab`, and `${border-disabled}` in the disabled border
rules for inputs, the workspace switcher, buttons, checkbox/radio indicators,
and the progress bar. Keep `${border}`, `${border-header}`,
`${border-subtle}`, and `${border-options-bar}` in the section rules so the
Business Class panel-group frames, workspace frame, options-bar edge, menu bar,
and status bar remain yellow/gold.

**D4 — Tests.** `tst_design_system` checks the new token values, their neutral
colour at every level, the stylesheet rules that consume them, and unchanged
fallback values for Dark/Light/Midnight/Sand. `tst_theme_apply` checks the
restored Business Class stylesheet's neutral token values. The palette story
lists the new tokens.
