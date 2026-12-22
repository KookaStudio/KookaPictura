# Design

## Context

`Theme::tokens` feeds the stylesheet builder, `--dump-theme`, and the design
system tests. The options bar is a `QToolBar#optionsBar` rule in the global
stylesheet, currently sharing `${surface}` and `${border}` with the rest of the
chrome. Every theme colour must be a token, and derived brightness levels shift
surface tokens uniformly.

## Decisions

**D1 — Two explicit ramp fields.** Add `surfaceOptionsBar` and
`borderOptionsBar` to `Ramp` and shift both in `rampFor` with the other surface
tokens. Values at level 1:

| Family | `surface-options-bar` | `border-options-bar` |
|---|---|---|
| Dark | `#4d4d4d` | `#2e2e2e` |
| Light | `#e4e4e4` | `#b0b0b0` |
| Midnight | `#142f4c` | `#ff3d9a` |

Dark and Light match their existing `${surface}` / `${border}` values so their
rendered options bar is unchanged. Midnight's surface is a step darker than its
`#173a61` panel surface, and its hot-pink edge is a new accent that stays
distinct from the blue selection and accent tokens.

**D2 — Stylesheet rule.** Change the `QToolBar#optionsBar` rule to:
`background: ${surface-options-bar}; border-bottom: ${border-width-panel}px solid ${border-options-bar};`.
The border width stays the existing 1 px panel line.

**D3 — Design-system story.** The Options bar story names and displays the two
new tokens, and its note mentions the Midnight dark-blue surface and hot-pink
edge.

**D4 — Tests.** `tst_design_system` asserts the Midnight token values, the
darker-than-surface relation, the hot-pink channel relation, the stylesheet
rule, and unchanged Dark/Light values across all four levels.
`tst_theme_apply` asserts the restored Midnight stylesheet carries the new rule.
