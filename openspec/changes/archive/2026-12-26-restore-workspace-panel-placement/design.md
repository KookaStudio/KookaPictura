## Context

The [CS6 panel guide](https://www.photoshopessentials.com/basics/managing-panels-in-photoshop-cs6/) and [CC guide](https://www.photoshopessentials.com/basics/managing-panels-photoshop-cc/) distinguish a group from an individual tab. [Adobe's workspace restoration guide](https://helpx.adobe.com/uk/photoshop/desktop/get-started/learn-the-basics/restore-workspaces.html) describes workspace reset. The approved #928 layout and placement priority are application choices without a CS6 oracle.

## Goals / Non-Goals

Preserve widget identity, customized arrangements, the anchored flyout and the existing Measurement Log footer. Only registered panels receive homes. Other built-ins keep their layouts.

## Decisions

Retain the ordered hidden pages of the live group. Remember the visible subset when closing a group, the overlay rectangle when closing a float and the side, order, mode and width of a removed column on its surviving groups. Restore a column by adopting its own groups from the primary. Serialize this data with each group so workspace switching and reset naturally replace it. Mark omitted overflow panels as unassigned until first use. Treat explicit older saved entries as authoritative.

## Risks / Trade-offs

Closing the last page can remove a dynamic column. Re-resolve owners after transfer and keep empty primary chrome hidden. Keep dormant float geometry separate from open floats so a layout load never opens it.
