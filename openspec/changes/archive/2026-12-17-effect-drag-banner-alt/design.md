# Design

`QDrag` cannot change its pixmap once `exec()` runs, but Qt's own drag (xcb,
also Windows) picks the drag cursor per drop action on every move
(`QDrag::setDragCursor`). Each cursor image is a pointer arrow with the banner
below-right of its tip. Qt hot-spots a drag-cursor pixmap at its centre, so
the arrow tip sits at the centre of a mostly transparent image. The Ignore
action, over a row that refuses the drop, uses the starting wording.

On X11 the drop action, and so the cursor, is re-evaluated on the next pointer
motion. Qt's drag swallows key events while it runs, so a held-still pointer
updates once it moves.

ponytail: on `wayland` and `cocoa` the compositor owns the drag cursor, so the
fixed pixmap banner from `effect-drag-feedback` remains.
