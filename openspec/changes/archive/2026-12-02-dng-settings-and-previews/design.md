# Design

## Context

Raw open retains decoded camera pixels, a reduced preview source, the seed packet and the source's content hash. Save Image already has a cancellable worker and progress UI. The TIFF reader accepts classic TIFF and BigTIFF in both byte orders. A DNG can carry its raw and previews either in IFD0, a SubIFD, or the next-IFD chain.

## Decisions

- Retain the TIFF byte order and offset width. Copy directory entries in their original encoded form. Append replacement packets, preview data and amended directories, and point the TIFF header to the new IFD0. Keep original pixel data, directories, and out-of-line data at their original offsets. Follow only the image directory graph for previews and refuse malformed graphs before publishing. Retain the stage's source bytes and skip an unchanged XMP-only update.
- Build the primary preview from the current raw develop. Refresh the thumbnail as RGB and primary reduced images as JPEG. Preserve existing primary preview resolution when it fits the developed image and add missing preview entries; default a newly added JPEG to the existing medium preview size. Carry TIFF orientation consistently so a portrait preview displays upright while the raw's interpretation stays unchanged. Leave alternate previews and auxiliary images intact.
- Route OK and Done to the embedded packet for a DNG. Start the packet from the existing embedded data and overlay any Camera Raw properties from the seed. Then write the complete dialog model using the existing Camera Raw writer. An empty control uses the same reset semantics as an external settings save. Unknown settings stay in the packet. Export reads the database record explicitly and transfers Camera Raw properties, retaining unrelated metadata already at the destination. Keep Cancel and non-interactive opens read-only.
- Keep seeding order when Ignore Sidecar is off. When it is on, a DNG prefers its embedded Camera Raw settings, then the database. Leave any sidecar in place. The preference is `fileHandling.rawIgnoreDngSidecar`, default false, next to Save Camera Raw Settings In.
- Use the existing save job and progress UI for file updates. Check that the source still matches the open request, retain write permissions, and publish via a synced sibling temporary file. Refresh the pending source identity after a successful DNG rewrite so Save Image and additional settings commands can still use the open dialog. Preserve the database record across a preview-only rewrite by carrying it forward to the new content key if present.

## Risks and verification

- TIFF with unsupported or damaged directories fails before publication. Classic TIFF offsets bound the append at 4 GiB. Updates append replacement data, so repeated changed previews can increase file size.
- Format-provenance references are Adobe's published Digital Negative specification and the public Camera Raw settings guide. Application interoperability uses a manual reference check in addition to independent native readback and byte-preservation tests.
