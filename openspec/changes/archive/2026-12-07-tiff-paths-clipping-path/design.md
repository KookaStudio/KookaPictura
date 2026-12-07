# Design: tiff-paths-clipping-path

## Write

`RasterMetadata` gains `path_resources: Vec<ImageResource>`.
`path_resources::raster_resources(doc)` runs the existing
`with_document_paths(doc, doc.image_resources)` merge, then keeps only resources
1025, 2000-2997 and 2999. The merge preserves the stored block byte-for-byte
while the document's paths and designation still decode from it; otherwise it
rewrites them from `doc.work_path`, `doc.saved_paths` and `doc.clipping_path`.

`raster_metadata(doc)` fills that field and skips path resources in its opaque
`tiff_resources` pass, so they are never duplicated. `photoshop_block(true)`
appends the path resources to tag 34377. `RasterMetadata::is_empty` counts
them, so a document carrying only paths still gets the block. The JPEG branch
clears `path_resources` before its empty check, keeping JPEG output unchanged.

The same `RasterMetadata` drives both the buffered TIFF writer and the streamed
TIFF writer (#1320), so flat and layered TIFF saves share one code path.

## Read

`raster_image_resources` already returns a TIFF's tag 34377 block, with ICC
removed and XMP normalized. The open worker stores it in
`doc.image_resources`; it then calls the newly public
`pictura_codec::resolve_paths`, which derives the Work Path, saved paths and
clipping designation from the stored resources. The call runs before the
composite and history capture, so the first history state already has the
paths.

## Oracle

Pillow (a psd-tools dependency) reads tag 34377 from the written TIFF; the test
parses the resource framing and hands each path resource's data to psd-tools'
`Path.frombytes`, the same independent parser the PSD path oracle uses. The
test self-skips when psd-tools is absent.
