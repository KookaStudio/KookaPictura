# Design

## Context

`HueSaturationParams` currently carries only the relative Master and range
H/S/L values. `hue2` already stores a Colorize byte, a colorization triple, and
six 14-byte range records with four band points plus H/S/L; the decoder skips
the Colorize fields and unedited bands.

## Decisions

- Extend `HueSaturationParams` with `colorize: bool` and
  `colorize_hue/saturation/lightness`. Colorize hue is absolute degrees
  `0..=360`, saturation is `0..=100`, lightness is `-100..=100`. Validation
  rejects out-of-range values.
- In Colorize mode the kernel converts the pixel to HSL, replaces hue and
  saturation with the absolute colorize values, keeps the pixel's lightness,
  and applies the colorize lightness blend. Master and range edits are ignored.
- `hue2` byte 2 is the Colorize flag and offsets 4..10 are the colorization
  triple. To keep older Kooka files (which wrote flag 1 with a zero triple)
  readable, a set flag with an all-zero triple decodes as Colorize off.
- Encoding writes the six range records in slot order; ranges are assigned to
  the nearest free default slot. Range bands are validated as
  `begin_ramp -> begin_sustain -> end_sustain -> end_ramp` cyclic spans below a
  full turn.
- The dialog adds a custom `ColorRangeBar` widget and dedicated canvas tools
  built on `ToolController::setCanvasBrush`, matching Curves and Levels. The
  Properties panel edits Colorize through the descriptor page; band handles and
  canvas tools remain dialog-only.
- Colorize presets use the dialog's established Hue/Saturation table, moved
  into the shared built-in preset registry so both preset menus agree.

## Risks and trade-offs

Eyedropper add/subtract and on-image drag sensitivity are behavioural
approximations; the docs mark the exact Photoshop mapping as inferred. Ranged
and Colorize adjustments stay on the CPU path; the GPU inline route declines
them and falls back to the CPU composite.
