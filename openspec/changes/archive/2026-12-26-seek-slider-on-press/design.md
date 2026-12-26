## Context

Qt's default groove action in Fusion steps by a page. The shell already provides JumpSlider for direct positioning.

## Goals / Non-Goals

Share one gesture across standard sliders. Leave scroll bars, multi-handle widgets and Raw's custom non-linear control alone.

## Decisions

Use JumpSlider at construction sites, keeping QSlider's public API and native handle handling. Style geometry determines the direction and travel. Set slider position so Qt controls the timing of value changes. Keep Layer Style's narrower groove hit area. Avoid a global style hint that would also center a handle grabbed at its edge.

## Risks / Trade-offs

Future sliders must use the shared widget. Tests exercise direction, offsets, release semantics and synchronization with Match Color fields.
