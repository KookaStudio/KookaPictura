# Design

## Context

`theme.cpp` holds one explicit base `Ramp` per family and derives the other
brightness levels by shading surfaces. Dark and Midnight shade toward lighter
values; Light shades toward darker values and uses the dark select chevron.
Sand is a light-surface theme, so it follows the Light direction and chevron.

## Decisions

**D1 — Fourth family and index.** Extend
`enum class ThemeFamily { Dark, Light, Midnight, Sand }`, `kFamilyCount = 4`.
`familyName`/`familyFromName` map `"sand"`; `familyIndex(Sand)` is `3` and
`familyFromIndex(3)` is Sand. The preference schema normalizes `themeFamily` to
`0..=3`.

**D2 — Light-direction helper.** Add an internal `isLightDirection(family)`
returning true for Light and Sand, and use it for hover/shade direction,
`paletteFor` alternate rows, token derived shades, `contrastShade`, and the
select chevron asset (`ui.select-chevron-light`).

**D3 — Sand base ramp.** Add `kSand1Ramp` sampled from the reference
screenshot:

| Role | Sand (level 1) |
|---|---|
| content / body / control / icon | `#3a2e22` |
| selection / content on selection | `#b96a2b` / `#fff9f4` |
| tooltip | `#f4e9d8` / `#3a2e22` |
| link / disabled | `#a85a1f` / `#a0907e` |
| accent / notice | `#ff8a2a` / `#f2d04b` |
| window (recessed) / header | `#e2cfb7` |
| chrome / panel / active tab | `#f1e3d3` |
| workspace canvas | `#decfbb` |
| menu bar | `#ce9b78` |
| options bar / edge | `#f1e3d3` / `#ffa348` |
| middle panel (`surface-panel`) | `#decdb5` |
| color-panel footer (`surface-color-footer`) | `#d4bb9f` |
| selected layer row / text | `#e1c7ae` / `#3a2e22` |
| subtle border / layers field | `#cbb89f` / `#d6c2a7` |
| outer border | `#a88f72` |
| input / border | `#fdf6ec` / `#bfa98f` |
| control / border | `#f4e9d8` / `#bfa98f` |
| pressed / active | `#d8c3a8` |
| hover outline | `#a88d70` |
| graph fill / axis | `#cbb89f` / `#8a7560` |

**D4 — Menu bar token.** Add `surfaceMenuBar` to `Ramp`, shifted with the
surface levels and exposed as `surface-menu-bar`. `QMenuBar` uses
`${surface-menu-bar}`. Dark/Light/Midnight set it equal to their existing
`surface`, so their stylesheet values are unchanged; Sand uses `#ce9b78`.

**D5 — Panel and selection tokens.** Add `surface-panel`,
`surface-color-footer`, `layer-selected`, and `content-layer-selected` to the
token contract. `surface-panel` styles the middle Adjustments/Styles panel and
the Styles list; `surface-color-footer` styles the Color panel fields strip and
its inputs; the two layer tokens paint the Layers selected row and its dark
text. For Dark/Light/Midnight these preserve the existing computed colours;
Sand uses `#decdb5`, `#d4bb9f`, `#e1c7ae`, and `#3a2e22`.

**D6 — Selector, persistence, chrome.** Preferences General Theme gains `Sand`
with item data `3`; the design-system browser gains Sand; `--dump-theme` emits
Sand in `families`. The menu-bar toggle treats Sand as a light family (moon
icon; clicking switches to Dark). The existing Midnight hot-pink options edge
and Dark/Light options bar values remain unchanged.

**D7 — Tests.** `tst_design_system` checks Sand's keys, sampled colours, warm
surface direction, dark text contrast, distinct derived shades, orange options
edge, light chevron, and all levels. `tst_preferences_ui` checks the selector;
`tst_theme_apply` checks restore, persistence, brightness, moon icon, and the
options-bar rule; `tst_design_system_dialog` checks browser selection; the Rust
preferences test checks `themeFamily = 3`.
