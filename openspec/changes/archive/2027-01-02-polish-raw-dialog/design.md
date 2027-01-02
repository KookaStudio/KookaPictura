## Context

The eleven tabs already expose the modelled adjustments and share settings. Adobe documents [saved settings](https://helpx.adobe.com/camera-raw/desktop/get-started/overview-and-setup/camera-raw-settings.html) and [reset and comparison](https://helpx.adobe.com/camera-raw/desktop/get-started/overview-and-setup/introduction-camera-raw.html).

## Goals / Non-Goals

Provide direct editing and discoverable actions. Preserve rendering, current Basic Auto fallback and the dialog’s tab order. Adobe algorithm parity and XMP interchange are outside this presentation change.

## Decisions

Reuse AcrValueField for endpoints. Show Basic extent below the existing colour ramp. Keep panel names visible above the scrolling controls. Reset from the opening settings and use existing panel bindings for scoped defaults. Use a versioned Pictura file around the canonical settings text and the existing replacement signal to reload widgets.

## Risks / Trade-offs

Guard against partial writes and reject malformed files before replacing settings. Signal-block programmatic edits to avoid reentrancy. Expose the Auto fallback in its tooltip because there is no Raw Auto tone engine.
