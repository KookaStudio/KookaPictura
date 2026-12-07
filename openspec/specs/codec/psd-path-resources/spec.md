# codec/psd-path-resources Specification

## Purpose
Reads and writes the Work Path and the saved paths stored in the PSD path
resources block.

## Requirements

### Requirement: Work Path and saved paths in PSD

A PSD/PSB save SHALL write the document's Work Path as image resource 1025 and
each saved path, in Paths panel order, as resources 2000 onward named by the
path name, as path records in document-relative 8.24 fixed point. A read SHALL
restore the Work Path and saved paths from those resources. A document whose
paths still match its stored resources SHALL keep their bytes unchanged; other
image resources SHALL be preserved. The clipping path resource (2999) SHALL
follow the document's clipping path designation, under the requirement
"Clipping path resource".

#### Scenario: psd-tools reads the written paths

- **WHEN** the `path_resource_oracle` test writes a 200×100 document with a closed Work Path triangle and two saved paths (one open and one closed subpath, and an open line) and reads it with psd-tools' own path parser
- **THEN** psd-tools lists resource 1025 unnamed and 2000 `Outline` / 2001 `Path 2` with the same subpaths, closed flags, and anchors

#### Scenario: Round trip and verbatim re-emission

- **WHEN** the codec unit tests write and read paths, re-emit a section whose paths are unchanged, and delete every path
- **THEN** the paths read back within the fixed-point quantization, the unchanged section is byte-identical, and deleting the paths removes their resources while another resource survives

### Requirement: Clipping path resource

A read SHALL take the document's clipping path designation from image resource
2999: a Pascal string naming a saved path, optionally followed by the flatness
as 16.16 fixed point (signed 16-bit integer part, unsigned 16-bit fraction,
big-endian) and a 2-byte fill rule. A flatness of 0, or a resource that ends
after the name, SHALL read as blank. A save SHALL write 2999 as the name, the
flatness (0 for blank) and the fill rule 1, SHALL omit 2999 when nothing is
designated, and SHALL keep the stored bytes when they already describe the
designation. EPS output SHALL clip to the designated path and, with a
flatness, SHALL set it with `setflat` before the clip. The layout follows
GIMP's PSD reader and writer; Adobe's specification gives only the name.

#### Scenario: The designation round-trips [clip_psd_roundtrip]

- **WHEN** a document with saved path "Outline" designated at flatness 2.5 is written to PSD and read back, and the same is done with a blank flatness
- **THEN** the read designation is "Outline" at 2.5, and "Outline" with a blank flatness

#### Scenario: Resource bytes [clip_resource_layout]

- **WHEN** "Cut" is designated at flatness 1.5 and the resources are written
- **THEN** resource 2999's data is `03 'C' 'u' 't' 00 01 80 00 00 01`, and clearing the designation removes resource 2999 while the path resources stay

#### Scenario: EPS sets the flatness [clip_eps_flatness]

- **WHEN** a document whose designated clipping path has flatness 8 is saved as EPS
- **THEN** the PostScript has `8 setflat` before the clip path; with a blank flatness it has no `setflat`
