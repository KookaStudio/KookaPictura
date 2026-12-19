# Design

The dialog already retains a full-resolution camera source and a reduced copy. Several develop stages use image-wide coordinates or neighboring pixels. The document preview pipeline chooses a power-of-two level by zoom and uses TilePyramid for viewport crops.

- Retain the immutable camera source through shared ownership. Keep the existing reduced rendering for a prompt fit or slider update. At a finer required level, develop the selected camera resolution on one worker.
- Use the shared tile cache for viewport crops of the prepared level. A settings generation and level identify the worker result. Drop obsolete results and keep at most one worker and one prepared level per preview pane.
- Use edited native dimensions for zoom and tool coordinates. At 100%, one developed source pixel maps to one logical display pixel. The raw pane follows the editor's 3200% upper bound. Wheel and zoom clicks keep the cursor position anchored where the viewport allows.

Native zoom can require a full-resolution develop off the UI thread, using the same pipeline as the raw document so changes that depend on pixels outside the viewport stay in register.
