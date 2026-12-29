## Context

Adobe describes [grouping tabs](https://helpx.adobe.com/uk/photoshop/desktop/get-started/learn-the-basics/manipulate-panel-groups.html) and [drop zones and tear-off](https://helpx.adobe.com/photoshop/desktop/get-started/learn-the-basics/move-panels.html). Issue #929 specifies the open-flyout behavior. These references do not establish CS6 parity.

## Goals / Non-Goals

Allow insertion on the visible tab bar and append on the body. Keep existing resize grips, tear-off and rail gestures.

## Decisions

Resolve the hosted group before the dock behind it. Use the existing tab insertion and merge paths, selecting the incoming active tab after a merge. Draw the marker within the flyout because the dock viewport is not its ancestor. Route Escape through the active drag watcher so keyboard focus need not follow the pointer.

## Risks / Trade-offs

A drag can cross the canvas and create a temporary float. Exercise that path as well as direct drops, and ignore the source flyout so an outbound drag keeps its existing behavior.
