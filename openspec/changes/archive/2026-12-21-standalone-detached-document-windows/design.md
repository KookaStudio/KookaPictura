# Design

`status_readouts.{h,cpp}` becomes the single owner of the readout key list,
labels, and formatting. `StatusReadoutContext` carries the active view, current
tool, last operation time, save progress, and HDR exposure; the frame fills it
for the main status bar and supplies the same lookup to `DocumentRegistry` for
floating windows.

`DocumentFloatWindow` builds its footer menu from that shared list, keeps a
per-window readout key defaulting to `dimensions`, and asks the registry to
refresh its text when the key changes or when a live readout timer fires. The
registry routes that refresh through the frame hook so both status bars format
the same values. The header gains an icon label before the title.

Timing is measured around the outermost `CommandRegistry::dispatch` call and
exposed to the status readouts. Smart Objects and Layer Count are derived from
the layers snapshot, so they follow document edits without a second state.
