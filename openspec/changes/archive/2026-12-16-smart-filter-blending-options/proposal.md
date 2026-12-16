# Proposal: smart-filter-blending-options

## Why

CS6 gives every Smart Filter its own Blending Options: a blend mode and an
opacity applied to that filter's output before the next filter in the chain.
#984 authored each `filterFX` entry with Normal/100% `blendOptions`, but the
codec ignored them and the renderer always replaced the chain input with the
filter output. #998 tracks the missing per-filter blend mode and opacity.

## What Changes

- `SmartFilter` gains a blend mode and opacity, read from and written to the
  entry's `blendOptions` (`Md  ` and `Opct`) while unknown keys survive.
- `pictura-codec::set_smart_filter_blending` edits one entry's blend options on
  the preserved `SoLd`/`SoLE` descriptor and the typed view together.
- The renderer composites each enabled filter's output over its input with the
  Fade semantics (W3C blend mode plus opacity) before the next filter runs.
  Baking and the chain cache key follow the typed blend fields.
- The Layers panel's `Edit Smart Filter Blending Options…` item is enabled and
  opens a dialog with Mode, Opacity, Preview, OK, and Cancel. Modes are gated
  by the document's colour mode and bit depth as Edit > Fade does. Preview is
  live without history; OK records one undoable state; Cancel restores.

## Capabilities

### New Capabilities

- `imaging/smart-filter-blending`: per-filter blend mode and opacity in the
  chain renderer, baking, and cache key.
- `ui/smart-filter-blending-dialog`: the Smart Filter Blending Options dialog,
  preview, commit, undo, and mode gating.

### Modified Capabilities

- `codec/psd-smart-filters`: read, author, and edit `blendOptions`.
- `ui/smart-filter-context-menus`: Edit Smart Filter Blending Options… is
  enabled and opens the dialog.

## Impact

`pictura-core` (`SmartFilter`), `pictura-codec` (`smart_object`,
`smart_filter`), `pictura-render` (`smart_filter`, `layer_source/key`),
`pictura-app` (`layers_smart_filters`, `smart_filter_blending_dialog`),
`ROADMAP.md`, `PARITY.md`. Closes #998.
