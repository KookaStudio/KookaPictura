# Design

## Context

The canvas context route accepts only handlers advertising a menu. Brush and Stamp request the frame-owned `BrushPresetPicker`; Background Eraser does not. The picker uses shared `PaintOptions` for Size and Hardness and `BackgroundEraseGroup` for separate Size and Tolerance controls, but has no Spacing, Angle or Roundness fields. Sampling is a combo in `options_bar_erase.cpp`. Brush outlines are drawn by `ImageView::paintBrushOutline`, which snaps their centre in the screen frame. Existing `BackgroundEraseGroup` serialization already contains both dynamics values; the exhaustive persistence fixture predates them.

## Goals / Non-Goals

**Goals:** Make the same controls reachable from both bar and canvas, visibly represent the sampling and pressure state, and mark the sample point without affecting other tools. Preserve the existing engine, options availability and tablet fallback.

**Non-Goals:** Change Magic Eraser, unrelated brush cursors or brush dynamics; claim a pixel-exact Adobe cursor or introduce new dependencies.

## Decisions

- Background Eraser advertises a canvas context menu and requests the existing picker, which already positions itself and supports both entry points. Add eraser-only Spacing, Angle and Roundness fields bound to the existing `PaintOptions` setters and refresh callbacks; Size/Hardness and dynamics remain shared. Respect each setter's existing ranges and ensure a selected preset, bar change or external options update is reflected on reopening. Do not fork a second picker or an independent tip model.
- Use exclusive checkable `QToolButton`s with distinct theme-tinted project icons, labels, accessible names, tooltips and keyboard focus. Map the existing sampling enum 0/1/2 without changing its engine meaning. A controller signal from the existing group keeps buttons synchronized when state changes elsewhere; reopen reads the model. Maintain icon provenance and resource registration for any new vector assets.
- The pressure icon reflects Size control == Pen Pressure. Turning it on remembers the previous non-pressure mode (Off or Stylus Wheel) and forces Pen Pressure; turning it off restores that mode. Directly choosing a Size control updates the icon and the remembered non-pressure value. Do not modify the global `PaintOptions::pressureSize` or the separate Tolerance control; pre-existing Brush/Pencil forced pressure state stays intact. The stored Size and Tolerance options keep their existing persistence and availability, including missing-tablet neutral fallback.
- Extend the existing outline state with an explicit Background Eraser hotspot flag, set only while this tool owns a normal brush cursor. Paint a small high-contrast screen-space marker centred on the same image point used for sampling and transformed through the existing zoom, offset, rotation and DPR paths. Preserve existing ring radius, cancellation, panning and refusal behavior; clear the flag on tool change. The overlay avoids introducing a second OS cursor with a different hotspot.
- Add an opt-in screenshot path in the existing Qt interaction fixture: when an environment variable names a destination, save the actual rendered options bar, picker and canvas after showing the new UI. Do not overwrite or use the existing `build/run-pictura`, which predates this change; generate evidence only from the future exact-head build. No reference image is committed by this change.

## Risks / Trade-offs

- [UI model changes bypass normal signals on restore] → refresh from authoritative option groups on tool activation/picker open and test direct and persisted updates.
- [A pressure override loses a previously selected wheel mode or leaks into another brush] → exercise both transitions and global shared pressure state alongside the independent tolerance setting.
- [The marker drifts under rotated, zoomed or fractional-DPR canvases] → inspect rendered canvas pixels and the mapped sampling position, including small tips and lifecycle transitions.
- [Unverified CI headless failure] → include `tst_tool_options_persistence` in later verification; missing dynamics fixture fields are a plausible source, not a proven diagnosis.
