# Design

## Context

`theme.cpp` holds explicit base ramps per `ThemeFamily` (`kLevel1Ramp` for
Dark, `kLight1Ramp` for Light), then derives the other brightness levels with
`Theme::shade`. The family preference is an integer (`0` Dark, `1` Light)
persisted through the typed preferences store and mapped to `ThemeFamily` at
several call sites.

## Goals / Non-Goals

**Goals:**

- A third family, Midnight, with its own explicit base ramp and the same token
  keys and four brightness levels.
- Selectable from Edit > Preferences > General > Theme, persisted, restored at
  startup, and included in the design-system browser and theme dump.
- Dark and Light values unchanged.

**Non-Goals:**

- Implementing the other themes in issue #1951 (Sand, Rusty, Flamingo,
  Business Class); they remain separate work.
- Changing the menu-bar toggle's light/dark semantics.
- Adding a new theme asset; Midnight is a dark-direction family and reuses the
  existing light-coloured select chevron.

## Decisions

**D1 — Third family and index helpers.** Extend
`enum class ThemeFamily { Dark, Light, Midnight }`, `kFamilyCount = 3`. Add
`Theme::familyFromIndex(int)` and `Theme::familyIndex(ThemeFamily)` so the
preferences/session integer mapping lives in one place. Unknown stored values
map to Dark. `familyName`/`familyFromName` round-trip `"midnight"`.

**D2 — Midnight base ramp.** Add `kMidnight1Ramp` sampled from the reference
screenshot:

| Role | Midnight (level 1) |
|---|---|
| content / body / control | `#e2eaf4` |
| icon / highlighted text | `#ffffff` |
| selection | `#245892` |
| link | `#6fa8dc` |
| disabled text | `#5a7696` |
| accent / notice | `#2a7fff` / `#f2d04b` |
| window (recessed) / header | `#142f4c` |
| panel / active tab | `#173a61` |
| workspace canvas | `#0f2033` |
| table/list field | `#173355` |
| subtle border | `#234a73` |
| outer border | `#0b1a2b` |
| input | `#102c49` / `#2c5887` |
| control | `#1b426e` / `#2c5887` |
| pressed / active control | `#102a46` / `#0e2440` |
| hover outline | `#3a6fa3` |
| graph fill / axis | `#234a73` / `#6f8fb5` |

Midnight derives levels and shades in the same (lighter) direction as Dark, so
`rampFor`, `paletteFor`, `tokens`, and `contrastShade` keep treating anything
other than Light as dark-direction.

**D3 — Selector and persistence.** Preferences General Theme gains
`Midnight` with item data `2`; `setThemeFamily` uses the shared index helper.
The frame restores and saves the clamped index; the schema normalizes
`themeFamily` to `0..=2` with default `0`. The design-system browser gains a
Midnight family entry; `--dump-theme` emits dark, light, and midnight in its
`families` array.

**D4 — Tests.** `tst_design_system` checks Midnight's token keys, sampled
default colours, text/surface contrast, distinct derived shades, level
variation, and chevron selection. `tst_preferences_ui` checks the Theme
selector lists and applies Midnight; `tst_theme_apply` checks startup restore,
persistence, and brightness staying on Midnight; `tst_design_system_dialog`
checks the browser family entry; the Rust preferences test checks schema
normalization.

## Risks / Trade-offs

- [Saturated blue surfaces may make derived shades clamp] → the tokens use
  non-zero HSV value and moderate saturation, and tests assert derived tokens
  stay distinct.
- [Duplicated family index mapping could drift] → centralize it in
  `Theme::familyFromIndex`/`familyIndex`.
- [A third family could affect the existing light/dark toggle] → the toggle
  keeps its 0/1 semantics; Midnight is treated as dark for its icon, matching
  the dark-direction shade rules.

## Migration Plan

No migration needed: an existing profile without `themeFamily` loads `0`
(Dark), and valid `0`/`1` values keep their meaning. Rollback is a revert.

## Open Questions

None.
