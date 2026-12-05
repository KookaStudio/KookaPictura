## Context

Pen appearance uses Shape options and an active document guard. Path Selection owns commands that require selected components.

## Goals / Non-Goals

Provide compact themed menus. Preserve path target validation, edit history and direct picker access. Keep unsupported renderer controls disabled.

## Decisions

Use Qt menus with widget actions and the existing palette and dialog controls. Share the path display options with Path Selection and use the existing selection handoff before component-specific commands.

## Risks / Trade-offs

Selection-sensitive operations must refresh availability when their menu opens. Document setters and renderer support continue to control which settings can be edited.
