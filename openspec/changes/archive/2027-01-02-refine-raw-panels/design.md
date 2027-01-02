## Context

The supplied screenshots 1–6 describe the intended grouping and control shapes. [Adobe Lens Corrections](https://helpx.adobe.com/camera-raw/desktop/using/correct-lens-distortions-camera-raw.html) describes the two colour ranges. Existing Raw settings already represent them and the curve parameters.

## Goals / Non-Goals

Match the requested interactions and visual roles while keeping the existing settings format and eleven tabs. Draw original icons in the project style.

## Decisions

Use theme tokens and shared slider widgets. Keep the four tonal adjustments and move the three split positions to ordered graph handles. Show editable point coordinates. Reuse zoom and preview infrastructure to avoid repeatedly scaling a low-resolution image. Keep keyboard access and tooltips when replacing text with icons.

## Risks / Trade-offs

Theme contrast, hit testing at coincident limits and stale preview results require focused regression coverage. Keep the current preview until finer detail arrives.
