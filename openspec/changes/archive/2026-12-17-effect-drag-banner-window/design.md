# Design

`showEffectDragBanner` returns a frameless, input-transparent `QLabel` window
owned by `startDrag`, so it closes when `QDrag::exec()` returns. Qt's drag
swallows mouse moves while it runs, so a 16 ms timer moves the window to the
pointer. `QDrag::actionChanged` selects the wording; a refused drop uses the
starting wording.

Input transparency keeps the window from becoming the drop target when the
pointer overtakes it. As before, on X11 the drop action is re-evaluated on the
next pointer motion, so a held-still pointer updates once it moves.
