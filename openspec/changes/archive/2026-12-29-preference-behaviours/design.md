## Context

The Preferences dialog stores a pane setting itself and emits one change signal, after which the frame applies every setting. The five settings reuse that path.

## Decisions

- **A long operation is one that showed its progress window.** That is 250 ms, the delay the job runners already use. Background saves use the same limit. A cancelled job does not beep.
- **One beep per batch.** The beep waits 300 ms and a new job takes it over, so placing or processing many files ends with one beep.
- **Dynamic Color Sliders off freezes the gradients during a drag.** The colour field and ramp keep their colours until the button is released, and the markers still move. The picked colour does not depend on the frozen gradient. CS6 has separate channel sliders here; Pictura has a field and a ramp, so this is an approximation.
- **Text drop shadows are drawn by the application style.** It draws a translucent white copy one pixel below text painted in a panel group. Text that a panel paints itself, such as layer rows, and rich text are not covered.
- **The slice badge has its own place beside the number.** It does not move when numbers are hidden. The document model has no layer-based slices, so only Image and No Image are marked.
- **File Extension applies to Save As and Save a Copy.** Save keeps the document's path. With Use Upper Case the dialog also proposes the upper-case name, so its overwrite question is about the file that will be written.

## Risks / Trade-offs

- A typed extension in the other case is changed after the dialog's overwrite question, as it was before this change. On a case-sensitive file system the question can then name a different file.
- Show Slice Badges is on by default, as in CS6, so slices gain a small mark after the upgrade.
