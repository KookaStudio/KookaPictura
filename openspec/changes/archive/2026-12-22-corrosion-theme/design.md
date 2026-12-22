# Design

## Context

`theme_ramps.h` holds one explicit level-1 `Ramp` per family and derives the
other brightness levels by shading surfaces and borders; `theme.cpp` turns the
ramp into tokens and the global stylesheet. The screenshot in issue #1951 shows
a dark earthy brown workspace, taupe chrome, a dark-brown menu bar, brown
document/panel header strips, a warm taupe layers field, a lighter selected
layer row, and a taupe options bar with a dark edge.

## Goals / Non-Goals

**Goals:**

- A seventh family, Corrosion, with rusted-metal earthy brown surfaces, toned
  down warm accents, and light warm text/icons.
- Selectable in Edit > Preferences > General > Theme, persisted as
  `themeFamily = 6`, restored at startup, and listed in the design-system
  browser and `--dump-theme`.
- Dark, Light, Midnight, Sand, Business Class, and Flamingo values and
  appearance unchanged.

**Non-Goals:**

- Changing the menu-bar toggle's light/dark semantics or adding new assets.
- Reproducing document data colours (the reference's colour picker gradient is
  not a theme colour).

## Decisions

**D1 — Seventh family and index.** Extend
`enum class ThemeFamily { Dark, Light, Midnight, Sand, BusinessClass, Flamingo, Corrosion }`,
`kFamilyCount = 7`. `familyName`/`familyFromName` map `"corrosion"`,
`familyIndex(Corrosion)` is `6`, and `familyFromIndex(6)` is Corrosion. The
preference schema normalizes `themeFamily` to `0..=6`.

**D2 — Corrosion base ramp.** Add `kCorrosion1Ramp`:

| Role | Corrosion (level 1) |
|---|---|
| content / body / control | `#e2d9cd` / `#ddd4c7` / `#e2d9cd` |
| icon / tooltip surface | `#e6ded3` / `#2b221d` |
| tooltip text | `#e6ddd1` |
| selection / content on selection | `#8a5a3c` / `#fff8f0` |
| accent / link | `#c47b4a` / `#d6a878` |
| disabled | `#a69a8d` |
| notice / notice text | `#f2d04b` / `#1e1e1e` |
| window (recessed) / header / panel | `#62564b` / `#65584e` / `#7b7260` |
| chrome surface / active tab / options bar | `#7d7060` / `#7d7060` / `#7d705e` |
| workspace canvas | `#423834` |
| menu bar | `#453934` |
| color-panel footer / selected layer row | `#6e6255` / `#95887b` |
| selected layer text | `#f7f2ea` |
| primary border / header border / subtle border | `#5a4e44` / `#5b4f45` / `#6a5d51` |
| column border / tab border / options-bar edge | `#65584e` / `#5c5046` / `#625649` |
| disabled border | `#6e6255` |
| layers/list field | `#746759` |
| input surface / border | `#6a5e51` / `#8b7d6e` |
| control surface / border | `#6f6356` / `#8b7d6e` |
| pressed / active control | `#5f5348` / `#594e44` |
| hover control border | `#a39483` |
| graph fill / axis | `#6b5e52` / `#a39585` |

Corrosion follows the dark direction (lighter with brightness level) and uses
the dark-family light select chevron and the sun theme-toggle icon.

**D3 — Options-bar treatment.** Corrosion uses `surface-options-bar` `#7d705e`
and `border-options-bar` `#625649`, matching the taupe options band and its
dark-brown bottom edge in the reference.

**D4 — Selector, persistence, browser, dump.** Preferences General Theme gains
`Corrosion` with item data `6`; the design-system browser gains the same entry;
`--dump-theme` emits `corrosion` in `families`. The menu-bar toggle treats
Corrosion as dark (sun icon; clicking switches to Light).

**D5 — Tests.** `tst_design_system` checks Corrosion's keys, sampled colours,
options-bar rule, earthy palette, levels, chevron, and unchanged other
families. `tst_preferences_ui` checks the selector; `tst_theme_apply` checks
restore, persistence, brightness, sun icon, and options-bar rule;
`tst_design_system_dialog` checks browser selection; the Rust preferences test
checks `themeFamily = 6`; the icon and clone-overlay family loops include
Corrosion.
