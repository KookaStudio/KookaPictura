## Context

The [CS6 reference](https://help.adobe.com/archive/en/photoshop/cs6/photoshop_reference.pdf#page=198) describes thumbnail double-click and saving source edits back to the Smart Object. Adobe's [linked placement guide](https://helpx.adobe.com/photoshop/desktop/create-open-import-images/import-files/place-a-file-in-photoshop.html) distinguishes an embedded copy from a link to the original file.

## Decisions

- Reuse the Layers panel Edit Contents signal for a Smart Object's content thumbnail. A group, layer name, mask, effect, or ordinary pixel thumbnail keeps its existing behavior.
- Store embedded PSD/PSB content as a native PSB in an app-owned per-editor temporary directory, open it clean, and title the tab with the sanitized layer filename. Keep the backing path out of Recent. Preserve the existing external vector editor. Reuse normal file-backed tabs for direct local linked PSD, PSB, PNG, JPEG, and TIFF when their known source format matches the path. Show the exact source path and obtain confirmation before checking or opening the file.
- Run temporary PSB writing through the native save worker and parent source replacement through the cancellable document worker. Check parent generation and layer content identity before publishing, and mark the editor clean only for the revision that reached the parent. Closing either document during publication cancels the parent update. Closing the parent releases the private file and detaches the editor as an ordinary untitled document.
- Retain validated dimensions and frame count by payload identity in a bounded cache separate from decoded pixels. The replacement worker supplies these facts and reuses the decoded PSB to warm the raster cache. If the full source exceeds the raster budget, use the exact placed raster when that fits. The pixel cache follows its existing budget and invalidates the placed raster on source or size changes. Command refreshes read only the source facts. Parent recomposition can still build a source after a cache miss.
- Track the editor, origin, source ID, exact link and origin generation. Reuse an existing source tab and coalesce repeated opens. A successful save to the original linked path refreshes the authorized parent's shared source using its existing worker. A discarded edit or Save As to a different file does not refresh the original.

## Parent presentation after a PSB save

The editor worker warms the same clipped filter entry that CPU and GPU presentation consume. The entry uses the embedded source key, including nesting, stack mode and text state, plus parent geometry, color mode and filter settings. A changed revision cannot reuse stale pixels. Cache admission remains byte bounded. The completed chain becomes more recent than its input so it survives when only one fits. An unmasked CPU draw skips the second base lookup that could evict the chain. Masks still mix against the original source.

Layers thumbnails sample unfiltered source pixels when raster channels are absent. They prefer the prepared placement or native raster and retain only a small preview on a cold miss. A cold preview may decode the payload once. It never evaluates the parent Smart Filter chain.
