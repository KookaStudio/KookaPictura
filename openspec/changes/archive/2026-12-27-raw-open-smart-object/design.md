# Design

## Context

Embedded Smart Object sources render through one 8-bit path that reads a PSD payload. A Camera Raw smart filter runs over the rendered 8-bit pixels with a relative white balance. A raw file needs its settings in the develop itself, where the white balance is absolute and Exposure acts before the clip.

## Decisions

- **The settings live in a marked Camera Raw smart filter.** The filter keeps the standard id and `Fltr` keys and adds a private boolean, `PkRw`, meaning "these settings develop the embedded raw". The source decode reads the first enabled marked filter; the filter chain skips marked filters. An unmarked Camera Raw filter keeps its relative meaning, so imported files are unaffected. The filter's own blend mode, opacity and mask have nothing to act on.
- **The layer has no raster proxy**, like a placed PSD. Hiding, showing or deleting the filter then changes the picture through the source cache key, which includes the active develop settings. An imported raw Smart Object that does carry baked pixels keeps showing them, and an edit or a reset is refused: its settings may be an adjustment over the develop, or not readable at all, so a redevelop would lose its look. A hidden filter keeps its crop and rotation, since the layer was sized for them; deleting it refits the layer to the uncropped image at the same scale and centre.
- **The develop moves from the app to `pictura-render`** unchanged, so the open, the dialog preview and the Smart Object render share one function.
- **Settings are developed as stored.** The filter codec rounds some controls, so the open and the commit develop from the encoded settings, and a reopened file renders the same pixels.
- **Geometry belongs to the layer.** Crop and rotation run in the develop. A re-edit that changes the developed size keeps the layer's scale and centre; the canvas does not change.
- **The open re-reads the raw file** rather than keeping its bytes in memory while the dialog is open, and refuses if its content hash no longer matches the decoded one. The DNG settings update on OK already refreshes that hash.
- **The re-edit previews on a scratch view**, as Image Processor does, so the open document's own state is not touched. OK runs the existing Pictura Raw document job.

## Risks

- A cache miss decodes and demosaics the raw again. A developed image larger than the source cache budget (256 MB by default, about 64 megapixels) is decoded for each composite. A spill-backed source is the upgrade path.
- Photoshop may not read the settings back from our file; there is no oracle for it. The behaviour is approximate parity.
