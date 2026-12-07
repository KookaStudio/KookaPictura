# codec/tiff-path-resources Specification

## Purpose
Writes the Work Path, saved paths and clipping designation into a TIFF's
Photoshop resource block (tag 34377) and restores them when the TIFF opens.

## Requirements

### Requirement: TIFF saves carry the document's paths

A TIFF save SHALL write the document's Work Path as image resource 1025, each
saved path in Paths panel order as resources 2000 onward named by the path name,
and the clipping designation as image resource 2999, inside the Photoshop
resource block (tag 34377). The path records SHALL use the same encoding and
document-relative 8.24 fixed point as the PSD path resources. A document whose
paths and designation still decode from its stored resources SHALL keep those
bytes unchanged; a document with no paths and no designation SHALL write no path
resources. Other Photoshop resources in the block SHALL be preserved, and JPEG
and PNG output SHALL NOT gain path resources.

#### Scenario: A TIFF round-trips paths and the clipping designation [tiff_paths_roundtrip]

- **WHEN** a document with a Work Path, two saved paths and a clipping
  designation is written as a TIFF and its tag 34377 block is decoded
- **THEN** resources 1025, 2000, 2001 and 2999 carry the same subpaths, names and
  clipping name/flatness as the document

#### Scenario: A document without paths writes none [tiff_paths_absent]

- **WHEN** a document with no Work Path, saved paths or clipping designation is
  written as a TIFF
- **THEN** tag 34377 has no path resources, and a document with only other
  metadata still writes them

#### Scenario: An independent reader parses the path records [tiff_paths_oracle]

- **WHEN** the oracle test writes a TIFF and Pillow reads tag 34377, handing each
  path resource to psd-tools' path parser
- **THEN** psd-tools reports the same resource ids, names, closed flags and
  anchors as the PSD path oracle

### Requirement: TIFF open restores the document's paths

When a TIFF with a Photoshop resource block opens, the reader SHALL derive the
document's Work Path, saved paths and clipping designation from image resources
1025, 2000-2997 and 2999, as a PSD read does.

#### Scenario: Opening a written TIFF restores its paths [tiff_paths_open]

- **WHEN** the Photoshop block of a written TIFF is read and resolved into a
  document
- **THEN** the Work Path, saved path names and geometry, and the clipping
  designation match the document that was written
