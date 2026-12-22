# Design

## Context

`theme.cpp` holds one explicit level-1 `Ramp` per family and derives the other
brightness levels by shading surfaces and borders. `border` draws panel/tab and
workspace outlines, `border-subtle` draws column and section rules,
`border-header` draws header rules, and `border-options-bar` draws the options
bar's bottom edge. The panel and tools columns already use `border-subtle`;
Business Class can therefore make sections read as yellow-bordered without
per-widget stylesheets.

## Goals / Non-Goals

**Goals:**

- A fifth family, Business Class, with a dark charcoal ramp and clearly yellow
  section borders sampled from the reference screenshot.
- Selectable in Edit > Preferences > General > Theme, persisted as
  `themeFamily = 4`, restored at startup, and listed in the design-system
  browser and `--dump-theme`.
- Dark, Light, Midnight, and Sand values and appearance unchanged.

**Non-Goals:**

- Implementing Rusty or Flamingo from issue #1951.
- Changing the menu-bar toggle's light/dark semantics or adding new assets.
- Reproducing document data colours (the reference's purple picker and green
  foreground swatch are not theme colours).

## Decisions

**D1 — Fifth family and index.** Extend
`enum class ThemeFamily { Dark, Light, Midnight, Sand, BusinessClass }`,
`kFamilyCount = 5`. `familyName`/`familyFromName` map `"business-class"`,
`familyIndex(BusinessClass)` is `4`, and `familyFromIndex(4)` is
BusinessClass. The preference schema normalizes `themeFamily` to `0..=4`.

**D2 — Business Class base ramp.** Add `kBusinessClass1Ramp` sampled from the
reference screenshot:

| Role | Business Class (level 1) |
|---|---|
| content / body / control | `#e2e2e2` |
| icon | `#f0f0f0` |
| selection / content on selection | `#4e4f53` / `#ffffff` |
| tooltip surface / text | `#1b1d20` / `#e6e6e6` |
| link / disabled | `#c9b458` / `#6e7075` |
| accent / notice | `#c9b458` / `#f2d04b` (content `#1e1e1e`) |
| window (recessed) / header | `#25272b` / `#252728` |
| panel / active tab | `#2e3034` |
| workspace canvas | `#1f2125` |
| menu bar | `#2d2f33` |
| options bar / bottom edge | `#2e3034` / `#bdac50` |
| middle panel | `#2e3034` |
| color-panel footer | `#292b2f` |
| selected layer row / text | `#4e4f53` / `#f5f5f5` |
| primary border / header border | `#bdac50` |
| subtle border | `#7a7242` |
| layers/list field | `#282a2e` |
| input / border | `#26282c` / `#55575c` |
| control / border | `#303236` / `#55575c` |
| pressed / active control | `#24262a` / `#222428` |
| hover control border | `#8b8247` |
| graph fill / axis | `#3a3c41` / `#8a8d92` |

Business Class follows the dark direction (lighter with brightness level) and
uses the dark-family light select chevron. Its brightness levels shade the
border tokens with the surfaces so the yellow lines stay yellow.

**D3 — Explicit header border.** Add an optional `borderHeader` ramp field.
Existing families leave it invalid and keep the derived
`shade(surfaceHeader, -1)` value; Business Class sets `#bdac50` and shades it
with the level. The `border-header` token resolves to the explicit value when
present and the existing derived value otherwise.

**D4 — Yellow section rules.** Use the existing token-driven stylesheet and
add two section rules: `QMenuBar` gets
`border-top: 1px solid ${border-header}` and `QStatusBar` gets
`border-top: 1px solid ${border-subtle}`. Existing families get their existing
header/subtle shades on those rules; Business Class paints them gold. The
options bar, panel columns, tools column, workspace frame line, and panel tabs
already use `border-options-bar`, `border-subtle`, and `border`, so they turn
yellow through the Business Class ramp with no per-family CSS.

**D5 — Layer-row token use.** `LayerRowDelegate` currently reads the
`layer-selected` and `content-layer-selected` tokens only for Sand and
otherwise recomputes the same values from `contrastShade`. Read those tokens
for every family so Business Class's explicit selected-row colour and light
text apply; the fallback token values already equal the computed dark/light
values, leaving the other families unchanged.

**D6 — Selector, persistence, browser, dump.** Preferences General Theme gains
`Business Class` with item data `4`; the design-system browser gains the same
entry; `--dump-theme` emits `business-class` in `families`. The menu-bar toggle
treats Business Class as dark (sun icon; clicking switches to Light).

**D7 — Tests.** `tst_design_system` checks Business Class's keys, sampled
colours, charcoal surfaces, yellow border tokens at every level, section rules,
derived shades, chevron, and unchanged other families.
`tst_preferences_ui` checks the selector; `tst_theme_apply` checks restore,
persistence, brightness, sun icon, and border rules; `tst_design_system_dialog`
checks browser selection; the Rust preferences test checks `themeFamily = 4`.
