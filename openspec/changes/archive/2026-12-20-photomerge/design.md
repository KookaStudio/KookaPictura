# Design

## Context

The source controls and projection names follow the project's
[CS6 automation contract](../../../docs/09-automation/batch-processing.md).
The layout descriptions follow [Adobe Photomerge Help](https://helpx.adobe.com/photoshop/desktop/repair-retouch/clean-restore-images/create-panoramic-images-with-photomerge.html).
The current Edit > Auto-Align command matches each moving layer directly to a
reference and maps projected results back to its plane. Edit > Auto-Blend uses
its panorama seam labels to build masks and a multiband merged layer. Photomerge
shares the corresponding primitives and has its own output policy.

## Goals / Non-Goals

- Build an editable partial panorama from ordinary overlapping JPEG and PNG
  photos with the six distinct documented layout choices.
- Use deterministic feature matching, geometric fitting and panorama seam
  masks. Keep the existing Edit commands' semantics intact.
- The initial release covers disk-backed photos and an 8-bit RGB result.
  Live unsaved document content, Camera Raw, other formats, Bridge invocation,
  ExtendScript, content-aware fill, Extended 3D wrapping, and full 360-degree
  output are outside its scope.

## Decisions

1. **Use a typed job over an ordered source list.** Follow the existing Load
   Layers file-list pattern and wire a standalone File > Automate action.
   Explicit selection order also establishes bottom-to-top layer order. Folder
   enumeration runs off-thread, caps entry visits before filtering, and does
   not follow subdirectories or symlinks. Deduplicate inputs by file identity
   while keeping the first entry. Add Open Files uses the saved file on disk
   and shares the same preflight as Browse. Use the existing codec and color
   conversion path to normalize to common RGB working samples, preserving alpha
   and honoring supported EXIF orientation. Account for post-orientation
   dimensions. Probe bounded open handles and validate lengths, signatures and
   actual decoded shape against preflight. Use source names in error messages.

2. **Share Auto-Align's matching and model primitives.** Build bounded,
   alpha-weighted work images and cache each source's feature descriptors.
   Fitting reuses the established deterministic translation, similarity and
   homography estimators. With at most twelve sources there are at most 66
   pairwise matches, each sharing the existing feature and fitting caps.
   Accept an edge with at least eight inliers, at least 25% of tentative
   matches supporting the fit, and inlier bounds spanning at least eight work
   pixels along each axis in both images. Use the existing three-work-pixel
   model residual tolerance. The overlap score requires at least 100 covered
   samples and non-constant luma in both views. The edge needs positive score
   in both directions. Rank edges by mean overlap score, then inlier count,
   then source indices. Compose the resulting maximum-support overlap tree
   rooted at the middle source. Test repetitive and unrelated inputs.

3. **Choose the final coordinate space before rendering.** Use planar
   translation, similarity, or homography as appropriate for Reposition,
   Collage, and Perspective. Cylindrical and Spherical use the existing
   project/unproject functions, with a common focal-length approximation from
   source dimensions. Fit feature coordinates in the chosen space and place
   every source, including the reference, in that projected space. The
   Auto-Align command's projected map ends in the reference image plane, so
   reuse the shared projection math with a Photomerge-specific final map.
   Auto grades complete candidate plans on all pairs with eight or more
   tentative descriptor matches. For each pair score the composed relative
   map in both directions using the existing Auto-Align score (normalized
   luma cross-correlation times the square root of the covered sample
   fraction). Contribute zero for unscorable or nonpositive pairs. Average
   over the same pair set for both layouts and prefer Perspective within
   0.000001. Choose before full-size warping.

   For planar maps use the transformed source rectangle corners after
   checking the homogeneous denominator has one sign and is separated from
   zero throughout the rectangle. For curved maps first bound the exact
   monotone horizontal projection and the vertical extrema (including the
   x-coordinate nearest the projection axis). Map the resulting projected
   enclosure through the sign-checked homography. This encloses curved edges
   with possible transparent padding. Reject non-finite coefficients,
   non-invertible maps, orientation reversal, or projected coordinates
   outside the supported partial field. The curved union must be narrower
   than π times the shared focal length, with spherical height below the
   same limit. Floor minimum edges and ceil maximum edges before checked
   conversion and shifting the union to the document origin.

4. **Correct individual inputs before building work images.** Resolve the
   existing Lens Correction parameters separately for every source with usable
   metadata and an installed profile. Apply only the selected correction
   components to the source used by both matching and output. Aggregate
   skipped-correction notices by source and reason. Preserve coverage during
   correction and warping, including transparent pixels.

5. **Use the panorama seam masks directly.** Factor Auto-Blend's existing
   panorama label and raster mask stage into a callable path that also takes
   a work-grid cap. Supply Normal, full-opacity source layers. Apply masks to
   the warped layers before publication and avoid the merged-result and
   tonal-gain paths. Warping writes only each source's checked local rectangle.
   After mask expansion, repair coverage a row at a time using actual warped
   alpha. Set the sole covering layer's mask to 255. In overlaps where every
   masked alpha rounds to zero, reveal the topmost covering layer. Pixels
   with no source alpha stay transparent. Use canvas-width scratch arrays for
   the covering layer, coverage count and visible contribution. Charge that
   scratch and check cancellation each row. Blending off bypasses the mask stage. A PSD round trip exercises the normal
   mask and layer storage path.

6. **Admit memory for each phase before entering it.** Enforce the spec's file,
   pixel, source and folder limits with checked arithmetic before decode. Read
   only one encoded file at a time and retain only the needed normalized
   planes. Keep matching and projected-bound analysis separate from
   full-resolution warps. Use at most 1,000,000 cells for shared panorama
   seam analysis, including rounded grid dimensions. Keep one reservation
   owner for the job and hold or grow its process-wide governor reservation
   while the old allocations remain live. Charge maximum concurrent buffers
   using actual element widths, simultaneous copies, retained inputs and
   descriptors, bounded decode and lens-correction scratch, per-layer warped
   output and masks, seam labels and pyramid buffers, and generated-document
   installation and initial view work. Refuse a projected job cost over
   512 MiB or a reservation refused by the host. A cap on final dimensions
   alone does not bound aggregate layer storage or decoder scratch. Verify
   the PNG/JPEG decoder paths honor the admitted size before allocation and
   refuse paths whose workspace cannot be bounded. Keep the reservation
   through transfer to the live document's normal memory accounting.

7. **Publish once on the GUI thread.** Use the existing worker result and
   fresh-document installation pattern. Check cancellation between inputs,
   matching batches, and warp/mask rows and again before installation. Stage
   all decoded pixels and the resulting document off the workspace and hold
   no source-view mutation. Install one result marked modified, with no save path, only after the
   worker succeeds and the GUI still owns the job. The normal document close
   path then prompts to save. Cancellation, frame teardown, and any
   error discard private state and release the reservation. Keep the command
   disabled in the catalogue until this path is present end to end.

## Risks / Trade-offs

- Pairwise registration and a tree can accumulate drift, especially for long
  strips, parallax, repeated textures, moving subjects or little overlap.
  Low-confidence or invalid geometry produces an explicit refusal. The
  pipeline does not perform camera calibration, global bundle adjustment,
  deghosting, or loop closure.
- The heuristic focal length and partial cylindrical and spherical models
  approximate the documented layout behaviors. Extreme fields or mappings
  with singularities may be refused. Spherical output is a partial raster
  panorama with no 360 metadata or 3D wrap.
- Mask-only seams may leave exposure differences. A reduced seam grid can miss
  small objects within overlaps. Full-resolution alpha protection preserves
  single-source regions and avoids fully masked holes. The Photoshop blending
  and projection pipelines are closed,
  so this change documents behavior without an Adobe pixel-equivalence claim.
- Lens data can be absent, and the 8-bit working representation discards
  higher precision. A lens-data miss produces a named notice. The decoder estimate and retained layers are charged together, so photos
  below the 16-million-pixel header limit can still exceed the 512 MiB job cap.
