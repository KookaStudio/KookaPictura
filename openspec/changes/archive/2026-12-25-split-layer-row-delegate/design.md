# Design

## Context

On the target branch, paint already lives in layers_panel_paint.cpp. The internal header still defines most geometry and layers_panel_events.cpp defines nameBandRect, createEditor and updateEditorGeometry. The model header defines both LayerRowModel and LayersTreeView.

## Goals / Non-Goals

Preserve row metrics, hit regions, model roles, drop decisions, ownership and signal order. Exclude hook migration, visual changes and changes to document commands.

## Decisions

- Declare LayerRowDelegate in layer_row_delegate.h and put geometry and editor definitions in layer_row_delegate.cpp. Move the existing paint implementation into a companion layer_row_delegate_paint.cpp to keep each file under the size cap. Leaving geometry inline would keep its Qt drawing dependencies in every consumer.
- Give LayersTreeView its own header and implementation. Preserve the existing model interface and keep the model independent of view event handling. Avoid a forwarding include in the model header because that would retain the dependency.
- Use direct includes for model roles, panel declarations and view types as needed. Keep syntheticRow private to panel helpers. A replacement umbrella header would preserve unnecessary dependencies.
- Move the final filter and isolation method group from layers_panel.cpp to a panel source dedicated to filtering. This cohesive move should bring the file below 1,200 lines and eliminate its exception. Register all source moves in cmake/sources/panels.cmake.

## Risks / Trade-offs

- Shared row metrics could drift during extraction → preserve calculations verbatim and exercise hit testing and editor bounds together.
- Missing transitive includes or duplicated definitions → build the shell and affected Qt suites together after all moves.
- Drop targets could shift through proxy mapping → exercise both a group destination and refusal below Background.
