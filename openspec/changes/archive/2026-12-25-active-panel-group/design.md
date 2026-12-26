# Design

## Context

The Window and Type toggles share the registry handler in `menu_registrar.cpp`. [Adobe's grouping guide](https://helpx.adobe.com/photoshop/desktop/get-started/learn-the-basics/manipulate-panel-groups.html) describes Window selection, tab grouping and floating panels. Issue #928 supplies the last-active rule. CS6 parity has no independent oracle here.

## Goals / Non-Goals

Preserve widget identity, sibling order and layout compatibility. Keep the dedicated Measurement Log footer and workspace reconstruction independent of menu placement.

## Decisions

- Track mouse presses, panel keystrokes, explicit icon openings and successful drop destinations at the host, which can resolve groups across columns. A tab index change alone also occurs during hiding and restoration and would overwrite the user's choice. Modifier and menu keys can reach an earlier focus owner. A flyout shown by a menu request also leaves the last user activation unchanged.
- Use a [Qt guarded pointer](https://doc.qt.io/qt-6/qpointer.html) to tolerate destruction. Check current membership before moving because a deferred deletion can leave a detached group alive. Clear activation on workspace rebuild.
- Reuse the column's tab drop operation to transfer a hidden page. The normal visibility and flyout paths select and reveal it. Existing workspace serialization already records tabs by group and column.

The existing panel-column scenario `m43_flyout` applies throughout the lifetime of a rail flyout. When the splitter removes a neighboring column, the shell can keep its size. Observe the button and its ancestors, then read the current [widget screen coordinates](https://doc.qt.io/qt-6/qwidget.html#mapToGlobal) after [layout events](https://doc.qt.io/qt-6/qevent.html#Type-enum). A collapsed floating group keeps its original anchor because its button travels into the flyout.

## Risks / Trade-offs

A transfer can empty the source or change the rail. Reuse empty-group cleanup and refresh the rail. Restrict input tracking to this host so a second window cannot redirect an opening.
