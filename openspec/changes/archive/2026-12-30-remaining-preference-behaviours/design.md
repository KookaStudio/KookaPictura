## Context

The Preferences dialog stores a pane setting itself and emits one change signal, after which the frame applies every setting. The new settings reuse that path.

## Decisions

- **Resize Image During Place is on by default.** Place already fitted an oversized file to the canvas, so the default keeps that. `preferences.md` said off and is corrected.
- **The pixel-grid snap is on by default.** The pen and shape specs say on and cite a CS6 source; `preferences.md` said off and is corrected.
- **The pixel grid is the last snap target.** On each axis a guide, grid, layer, slice or document edge in reach wins; otherwise the value is rounded. A single point rounds its position. A path component, several points and a moved transform box round the distance, so their shape and sub-pixel offsets survive.
- **Direction handles do not snap.** Only anchors and dragged paths do, as the pen spec says.
- **A 90° rotation is shifted by up to half a pixel** when it leaves an axis-aligned box between pixels.
- **A raster file placed as a normal layer is rasterized in the place job.** The placement stays one history state. Enlarging a fitted layer afterwards resamples the fitted pixels. PSD, PSB, PDF and AI files are not raster images and stay smart objects.
- **Pasted PDF artwork is still fitted.** The setting covers Place and canvas drops.
- **Thumbnails are resource 1036:** a JPEG of at most 160 pixels on the long side, over white and in sRGB. The older BGR form, 1033, is removed when 1036 is written or dropped. The save worker averages the merged image, or composites in bands when the file omits it.
- **Ask When Saving asks in Save As and Save a Copy,** in the Save Options dialog that already asks about the profile. Save repeats the last answer, or keeps a thumbnail only if the file had one.
- **Auto-Update reuses Revert.** The update is one undoable Revert state. The watcher waits until the file stops changing, and until the document is idle.
- **Unsaved changes win.** A document with unsaved changes is not updated, and the status bar says so once.
- **The watcher compares size and modification time** with the values seen when the document was opened, saved or updated. Turning the setting on starts from the files as they are then.

## Risks / Trade-offs

- The snap default changes where vector edits land. The setting restores the old behaviour.
- `QFileSystemWatcher` does not report changes on some network file systems, so a document there may not update.
