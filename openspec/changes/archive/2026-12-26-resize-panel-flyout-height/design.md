## Context

The canvas-facing grip currently adjusts only width. The flyout hosts the original group, including interactive controls along its bottom.

## Goals / Non-Goals

Support vertical and diagonal sizing with either overlay host. Retain the current content-based size on reopening and the existing session format.

## Decisions

Reserve the bottom strip in the layout. Use the same drag handler for all grips, with the original geometry and global press delta as recommended by [Qt mouse event documentation](https://doc.qt.io/qt-6/qmouseevent.html). Match [Qt cursor directions](https://doc.qt.io/qt-6/qt.html#CursorShape-enum) for bottom-left and bottom-right. Clamp each moving edge independently against the screen or parent and the flyout minimum.

## Risks / Trade-offs

Grip stacking must survive reparenting a group on reopen. Test the actual hit widget under the pointer. The narrow bottom margin costs a few pixels of space.
