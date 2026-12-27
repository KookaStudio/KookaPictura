## Context

The existing ui/panel-refresh-lifecycle contract already covers same-surface
edits, document generation changes, visibility patches and stroke commits.
Layers, History, Layer Comps and Channels also listen independently for changes.

## Goals / Non-Goals

Centralize delivery while retaining prompt layer interaction and command
availability. Keep engine change reporting, panel chrome and menu behavior intact.

## Decisions

- PanelHost owns the ordered list and timing labels. Layers precedes dependent
  content. Selection updates caused by a host pass must not rebuild that content twice.
- The frame forwards the active document notification once. Queue Layers, Layer Comps and
  History for the next event turn to avoid resetting models in a widget callback.
  Keep lightweight channel state updates synchronous. Other
  panels use the existing 120 ms timer. A direct refresh consumes pending work.
- Region presentation after painting schedules fresh content independently of
  notifying edits. Keep the existing guard during dabs and visibility row patches.
  A region may update a queued snapshot but cannot postpone a structural edit.
  When a region advances history, deliver History on the next event turn so its source column is ready for interaction.
- Use the existing surface identity check before delivery to avoid stale work.

## Risks / Trade-offs

The two delivery times preserve existing editing behavior but require checking
both in tests. Public [Adobe Undo and Redo documentation](https://helpx.adobe.com/photoshop/desktop/get-started/set-up-toolbars-panels/use-undo-redo-commands.html)
provides behavioral context only. Timing is local policy based on
[Qt timer semantics](https://doc.qt.io/qt-6/qtimer.html), with no claim of CS6 timing parity.
