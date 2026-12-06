# Proposal: brush-size-preview-popup

## Why

While the Brush Preset picker is open the canvas shows no brush-size circle, so
the size being dialled in cannot be judged against the image (issue #440). CS6
keeps a live circle on the canvas that follows the Size control. The picker is
already a non-grabbing in-window overlay (#415/#306), so the pointer reaches the
canvas while the picker is open; what is missing is retaining the last canvas
pointer position, showing the ring when the picker opens, keeping it live from
the stored position while the pointer is on the picker, and clearing it on
close.

## What Changes

- `BrushPresetPicker` gains `opened` / `closed` signals emitted from its
  `showEvent` / `hideEvent`, and tells the controller when it opens and closes.
- `ToolController` retains the last image-space pointer position seen inside the
  canvas (hover or press) and gains `setBrushPickerOpen(bool)`.
- Opening the picker shows the brush outline at that retained position, falling
  back to the canvas centre when the pointer has not been over the canvas.
- `brushSizeChanged` / `brushTipChanged` refresh the ring from the retained
  position while the picker is open, even when the pointer is on the picker; the
  canvas's leave event no longer drops the pinned ring.
- Closing the picker clears the outline. The diameter is the existing
  `paint_->size()` and stays zoom-scaled through `ImageView::setBrushOutline`.

Out of scope: changing the picker's contents or geometry, and a preview for
non-brush tools.

## Capabilities

### Modified Capabilities

- `ui/brush-preset-picker`: the picker SHALL preview the current brush size on
  the canvas while it is open.

## Impact

`crates/pictura-app/cpp/panels/brush_preset_picker.{h,cpp}`,
`crates/pictura-app/cpp/tools.{h,cpp}`, `crates/pictura-app/cpp/tools_input.cpp`,
`crates/pictura-app/cpp/tools_marquee.cpp`, and a new
`tst_brush_outline` case. No engine crate or dependency changes.

## Provenance

The behaviour follows the issue's description of Photoshop CS6's live brush
circle while the picker is open. No Adobe source or binary was consulted.
