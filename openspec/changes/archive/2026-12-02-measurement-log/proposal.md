# Proposal

## Why

Extended already supports measurement calibration and writing tabular measurements to disk. Issue #510 supplies the missing Measurement Log that records, organizes, and exports measurements from open documents.

## What Changes

- Open the Measurement Log from Window > Panels and record from Image > Analysis or the panel.
- Append session records from the Ruler, the active Count group, or the current selection. Capture the document name and scale with the measured values.
- Choose data points and manage named presets, then select, inspect, sort, reorder, and delete entries in the log.
- Feed the selected rows and visible ordered columns to the existing measurement export writer.

## Capabilities

### New Capabilities

- `ui/measurement-log` covers recording, managing the session table, configuring the data points, and exporting from the panel.

### Modified Capabilities

## Impact

The Extended command catalogue and Qt panel host gain a measurement panel and actions. Rust handles record creation and uses the existing export writer. The existing calibration, Count storage, and PSD resource handling supply inputs. Scale Marker, DICOM, and Count PSD authoring belong to separate workflows.
