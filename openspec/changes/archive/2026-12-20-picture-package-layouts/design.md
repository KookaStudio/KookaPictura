# Design

## Context

The existing command catalogue contains a disabled Picture Package entry. The in-flight Contact Sheet code has a white page builder, aspect-fit geometry, thumbnail and text placement, conversion, flattening, and a prepared-document handoff to new views. The shared Automate raster path retains a checked working-memory estimate through the life of its decoded source. The Package job applies its own reservation for prepared pages and installed views. Adobe's guide describes repeated or individually assigned photos, layered or flat output, labels and an editable layout. The legacy 32-bit limitation refers to the plug-in host. [Adobe Picture Package guide](https://helpx.adobe.com/id_id/photoshop/using/print-photos-picture-package-layout.html)

## Goals / Non-Goals

Build the repeated-photo and mixed-photo workflow with a distinct native dialog and a reusable versioned layout format. The first slice covers JPEG and PNG from disk. Active-document and Bridge sources, recursive folders, Adobe preset import, snap-grid and canvas resize gestures, label metadata, and advanced label styling remain follow-ups. Users print completed packages through the ordinary Pictura print path.

## Decisions

- Keep layout storage independent from sources, color and output settings. Version 1 stores decimal millimeters as integer micrometers internally. This gives deterministic parsing, comparison, layout round-tripping and conversion without locale-dependent floats. Check bounds and overlap in physical units. Convert absolute edges to pixels with checked integer arithmetic using 25,400 micrometers per inch. Reuse the same rounded coordinate map for preview and output. Refuse slots whose rounded width or height collapses and slots too short for the label strip.
- Use two original starting layouts. The Letter preset uses the example in the spec. The A4 preset has four 76.2 × 101.6 mm slots on a 210 × 297 mm page, at X positions 15 and 110 mm and Y positions 20 and 145 mm, in row order. The editor uses a zone table and a schematic preview. A row is editable by numeric fields and selectable in the preview. A file can be assigned to a selected slot by choosing it or dropping it in the source preview. Folder mode repeats each source on its own page, so per-slot assignments apply only to File mode. Extend the existing open-jobs bridge with package declarations, with implementation in a separate module, and keep within the current bridge-file cap.
- Factor concrete region placement and document assembly from Contact Sheet. Keep its uniform-grid calculation and pagination local to its caller. Picture Package passes an ordered set of already-validated rectangles. Reuse aspect-fit logic, use integer-bounded placement that stays inside each rounded region and reserve `ceil(1.5 × point size × ppi / 72)` pixels for each enabled label. Use existing raster and type layer creation, flatten and color-mode conversion. Embed sRGB for RGB output and follow the window's working-profile defaults for target modes, including when there is no active document. Use the existing document resolution resource. Clamp label font size to a documented 6–72 pt range; default to 10 pt. Limit custom text to 256 Unicode characters. Create modified, unsaved views through the Contact Sheet handoff with the Picture Package operation label and the usual close confirmation.
- Process one distinct decoded source at a time. Reuse it for its slots on a page and release it before the next distinct source. Use the same capped source decode, fallible RGB and grayscale ICC conversion and EXIF orientation pipeline as Web Photo Gallery. Normalize source pixels before the package's independent best-fit rotation. Independently estimate the remaining peak before allocation. Reserve 40 bytes per page pixel for every retained page, 96 bytes per pixel once for temporary page operations, and 2 MiB per photo, label or background layer for bookkeeping and typography. Retain a reservation with the source workspace and with every unpublished page, including through the GUI handoff until normal document accounting begins. Factor the progress and cancellation pattern only where it preserves existing Contact Sheet behavior. Check cancellation between inputs, slots or pages and immediately before adding any tabs. Stage all new views before publishing the group.
- Save native layouts through the app's atomic single-file save path with the normal overwrite confirmation. Validate on load before replacing the current layout. Publish the exact version 1 grammar and a copyable example in the public command help.

## Risks / Trade-offs

- Reservations must cover accumulated pages, and must cover buffers during view installation as well as document assembly. Test both a low effective budget and the second-page handoff.
- Page precision and labels must agree with the print dialog. Test rounded shared edges, real document DPI and layer/flatten rendering. A reviewer can verify physical output using Actual Size with scaling disabled.
- Source label font availability varies. Use a fixed available test font and exercise clipping and the logical type content independently from font raster details.

## Migration Plan

There is no existing Pictura layout state to migrate. Load and Save accept explicitly selected native files. Any later format revision needs a versioned reader.
