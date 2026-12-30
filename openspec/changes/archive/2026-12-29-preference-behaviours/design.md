## Context

The Preferences dialog stores a pane setting itself and emits one change signal, after which the frame applies every setting. The five settings reuse that path.

## Decisions

- **A long operation is one that showed its progress window.** That is 250 ms, the delay the job runners already use. Background saves use the same limit. A cancelled job does not beep.
- **One beep per batch.** The beep waits 300 ms and a new job takes it over, so placing or processing many files ends with one beep.
- **Dynamic Color Sliders off freezes the gradients during a drag.** The colour field and ramp keep their colours until the button is released, and the markers still move. The picked colour does not depend on the frozen gradient. CS6 has separate channel sliders here; Pictura has a field and a ramp, so this is an approximation.
- **Text drop shadows are drawn by the application style.** It draws a translucent white copy one pixel below text painted in a panel group. A dialog or menu opened from a panel is not covered, and neither is text that a panel paints itself, such as layer rows, or rich text.
- **The slice badge sits beside the number.** It takes the corner when the number is hidden, so a small slice can still show it. The document model has no layer-based slices, so only Image and No Image are marked.
- **File Extension applies to Save As and Save a Copy.** Save keeps the document's path. The dialog proposes the name in that case, and corrects it after each type change, because Qt copies the upper-case suffix of the chosen type into the name. The dialog asks its own overwrite question about the path that will be written: Qt asks about the name typed or the row highlighted, which can be another file on a case-sensitive file system.

## Risks / Trade-offs

- Show Slice Badges is on by default, as in CS6, so slices gain a small mark after the upgrade.
