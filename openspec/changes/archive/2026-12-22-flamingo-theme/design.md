# Design

## Context

`theme_ramps.h` holds one explicit level-1 `Ramp` per family and derives the
other brightness levels by shading surfaces and borders; `theme.cpp` turns the
ramp into tokens and the global stylesheet. `border` draws panel/tab and
workspace outlines, `border-subtle` draws column and section rules,
`border-header` draws header rules, `border-column` draws panel/tools columns,
and `border-options-bar` draws the options bar's bottom edge. Tabs and input
fields share global stylesheet rules, so borderless treatment needs to be
driven by tokens rather than per-widget styles.

## Goals / Non-Goals

**Goals:**

- A sixth family, Flamingo, with light-gray surfaces, purple/pink/lavender
  accents, and dark charcoal text.
- Borderless tabs and input fields, with lavender borders reserved for the
  major sections.
- Selectable in Edit > Preferences > General > Theme, persisted as
  `themeFamily = 5`, restored at startup, and listed in the design-system
  browser and `--dump-theme`.
- Dark, Light, Midnight, Sand, and Business Class values and appearance
  unchanged.

**Non-Goals:**

- Implementing Rusty from issue #1951.
- Changing the menu-bar toggle's light/dark semantics or adding new assets.
- Reproducing document data colours (the reference's purple picker gradient is
  not a theme colour).

## Decisions

**D1 — Sixth family and index.** Extend
`enum class ThemeFamily { Dark, Light, Midnight, Sand, BusinessClass, Flamingo }`,
`kFamilyCount = 6`. `familyName`/`familyFromName` map `"flamingo"`,
`familyIndex(Flamingo)` is `5`, and `familyFromIndex(5)` is Flamingo. The
preference schema normalizes `themeFamily` to `0..=5`.

**D2 — Flamingo base ramp.** Add `kFlamingo1Ramp`:

| Role | Flamingo (level 1) |
|---|---|
| content / body / control | `#2b2b2b` |
| icon / tooltip surface | `#3b3345` / `#3b3345` |
| tooltip text | `#f7f2fa` |
| selection / content on selection | `#8e5fae` / `#ffffff` |
| accent / link | `#d96aa0` / `#7d4f9c` |
| disabled | `#a39aaa` |
| notice / notice text | `#f2d04b` / `#1e1e1e` |
| window (recessed) / header / panel | `#d9d2e1` / `#dcd9e1` / `#dcd9e1` |
| chrome surface / active tab / options bar | `#e4e4e4` / `#e4e4e4` / `#e4e4e4` |
| workspace canvas | `#d9d9d9` |
| menu bar | `#d9d2e1` |
| color-panel footer / selected layer row | `#d8cedf` / `#d8cedf` |
| selected layer text | `#2b2b2b` |
| primary border / header border / subtle border | `#c3b2d6` / `#c3b2d6` / `#d4c7df` |
| column border / tab border / options-bar edge | `#cbc0d8` / `#cbc0d8` / `#c3b2d6` |
| disabled border | `#d4cedb` |
| layers/list field | `#ece8f2` |
| input surface / border | `#f4f2f7` / `#bcaacf` |
| control surface / border | `#ece9f0` / `#c8c0d2` |
| pressed / active control | `#d8cedf` / `#d8cedf` |
| hover control border | `#a98cc0` |
| graph fill / axis | `#cbc0d8` / `#8f82a0` |

Flamingo follows the light direction (darker with brightness level) and uses
the light-family dark select chevron.

**D3 — Borderless tabs and fields via width metrics.** Add `tabBorderWidth` and
`inputBorderWidth` to `Ramp` (default `1`) and expose scaled
`border-width-tab` and `border-width-input` metrics. Flamingo sets both to `0`.
The stylesheet uses them for `QTabBar::tab`, `QTabBar#acrTabBar::tab`,
`QTabBar#panelTabBar::tab`, the shared input-family rule, the workspace
switcher, the layers filter fields, and the numeric-field arrow separator.
Existing families substitute `1` and keep their current outlines. Focus rules
draw a one-pixel selection ring so focus remains visible on borderless fields.

**D4 — Lavender section rules.** Flamingo's `border`, `border-header`,
`border-subtle`, `border-column`, and `border-options-bar` tokens are lavender,
so the existing token-driven menu bar, status bar, options bar, workspace frame
line, panel columns, tools column, and panel-group frames separate the major
sections without per-family CSS. Control borders use a muted lavender-gray.

**D5 — Ramp split.** `theme_ramps.h` receives the existing ramp data and
`rampFor` as a pure move so `theme.cpp` stays below the 1200-line cap while
adding Flamingo.

**D6 — Selector, persistence, browser, dump.** Preferences General Theme gains
`Flamingo` with item data `5`; the design-system browser gains the same entry;
`--dump-theme` emits `flamingo` in `families`. The menu-bar toggle treats
Flamingo as light (moon icon; clicking switches to Dark).

**D7 — Tests.** `tst_design_system` checks Flamingo's keys, sampled colours,
borderless tab/input rules, lavender section borders, levels, chevron, and
unchanged other families. `tst_preferences_ui` checks the selector;
`tst_theme_apply` checks restore, persistence, brightness, moon icon, and
border rules; `tst_design_system_dialog` checks browser selection; the Rust
preferences test checks `themeFamily = 5`.
