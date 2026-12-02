# Design

## Context

Issue #635 provides `DocumentMeasurementScale`, the Extended-only calibration actions, and `pictura_codec::measurement_export`. `DocumentSession` exposes the live Ruler and selection. Existing Count groups are exposed through document annotations. `PanelHost` owns the workspace panels and survives active-document changes.

## Goals

- Record across documents in one Extended session and preserve each record's source, values, and scale.
- Share recording between the Image > Analysis command and the panel.
- Pass exactly the table projection chosen by the user to the existing export writer.

## Decisions

- Store the records in a Rust object owned by the Qt panel. Use a table model with a sorting proxy. The panel projects selected rows in current visual order, including selected or visible columns in current header order, into the export request. Keep sort numeric for numeric data.
- Use the existing analysis submenu and the standard Window > Panels toggle. The Log stays part of PanelHost while the user changes documents. Both entry points resolve the tool and document at the moment of recording. Ruler and Count use the matching tool; otherwise an active selection supplies the measurement.
- Use the Ruler's existing distance/angle and protractor readouts, and the total already shown in the Count options for the active group. The selection engine scans runs from consecutive mask rows and joins shared-edge neighbors. Use nonzero coverage for topology, fractional coverage for area, raster edges for perimeter, and the bounds of contributing pixels for width and height. Aggregate per-component and cumulative values in raster order and limit each record to 4,096 final components and 16,384 working labels. Reuse component slots after their runs merge. The separate working limit keeps the histogram accumulators within a fixed memory bound even before a later scanline joins provisional components.
- Read the working composite in bounded bands through the existing picture reader for grayscale and histogram. Convert RGB samples to grayscale and compute the statistics separately from the per-channel bins. Values for non-8-bit sources follow the repository's byte composite and are scaled to the corresponding readout range. These are deterministic approximations of the undocumented native sampling and coverage rules.
- Save data-point presets and the current set with the user's application data. The selection of data points controls which cells are recorded. Applying a preset or changing calibration cannot backfill or overwrite older rows. Deleting a table column removes it from the table and export projection.
- Copy the selected records and columns into a background export job. Use the existing no-clobber TSV and histogram writer and surface its errors in the panel. Export uses the files and naming defined in `interop/measurement-log-export`.

## Risks and trade-offs

- A selection with many isolated areas can create many rows and histogram files. Keep geometry in runs and accumulators instead of a canvas-sized labels or picture buffer. Refuse an over-budget record without partially appending rows.
- The documented topics leave connectivity, native grayscale precision and mixed-source formatting open. Deterministic calculations and numeric order are covered independently of Photoshop.
