# Photomerge Specification

## Purpose

Assembles overlapping photos into a new panorama with separately editable source
layers and optional seam masks.

## Requirements

### Requirement: Photomerge source selection

File > Automate > Photomerge SHALL open without an active document. The
dialog SHALL offer Files and Folder sources, allow removal from the source
list, and offer Add Open Files for open, saved photos that qualify for the same
disk-based import. This control SHALL identify that it uses the saved files.
The dialog SHALL default to Auto with Blend Images Together on and both lens
corrections off. Photomerge SHALL accept 2 to 12 distinct regular JPEG or PNG
files. Explicit files SHALL keep list order. Folder mode SHALL list supported
regular files in the chosen directory only, excluding symbolic links and
ordering by case-insensitive filename with exact filename as a tie break. Unreadable or invalid listed
images SHALL fail the job with a source-specific message.

#### Scenario: Open and configure the command [photomerge_dialog]

- **WHEN** the menu command opens without a document
- **THEN** its two source modes, six layouts and three options are available with the documented defaults

#### Scenario: Resolve and order sources [photomerge_sources]

- **WHEN** a user adds, removes and re-adds explicit files, adds a saved open photo, or chooses a folder holding mixed-case filenames and a subfolder
- **THEN** the explicit list order and the defined folder order determine output layer order, duplicate files appear once, and subfolder contents are omitted

### Requirement: Panorama layouts and registration

The selected layout SHALL control registration and the resulting panorama
geometry. Perspective SHALL fit projective transforms around the middle source
(index `count / 2` in the ordered list, zero-based). Cylindrical and Spherical
SHALL fit and render in their respective projected coordinate spaces.
Collage SHALL permit translation, rotation and uniform scale while preserving
shapes. Reposition SHALL use translation alone. Auto SHALL choose one layout
for the whole panorama by comparing valid Perspective and Cylindrical
solutions, preferring Perspective when scores differ by at most 0.000001.
The score SHALL average overlap-weighted, normalized luma correlation over
the same candidate source pairs for both layouts. Sources SHALL connect through
credible overlaps, including overlaps through intermediate sources. An edge
requires at least eight geometrically consistent, spatially spread feature
matches, at least 100 valid overlap samples, and positive correlation.
A job SHALL report failed registration for disconnected sources, and
unsupported projection for singular, reflected or out-of-domain mappings.

#### Scenario: Perspective and Collage apply different models [photomerge_planar]

- **WHEN** overlapping synthetic images are registered with Perspective and Collage
- **THEN** Perspective recovers a known perspective warp around the middle source within 3 pixels at fixture landmarks, and Collage fits a similarity with landmark error at most 3 pixels and axis scales equal within 0.000001

#### Scenario: Reposition connects an overlapping chain [photomerge_chain]

- **WHEN** each consecutive pair in a three-image strip overlaps and the two ends share no content
- **THEN** Reposition recovers each crop origin within 1 pixel with a translation-only transform and keeps all three images

#### Scenario: Project to a cylinder or sphere [photomerge_projected]

- **WHEN** a wide source fixture is stitched under Cylindrical and Spherical
- **THEN** each output follows its projection's expected landmark geometry within 3 pixels, including the reference image, and the two layouts' known off-equator landmark heights differ by more than 6 pixels

#### Scenario: Auto chooses one valid projection [photomerge_auto]

- **WHEN** one or both Auto candidates produce a valid panorama
- **THEN** Auto chooses the valid candidate with the higher overlap score and resolves a tie to Perspective

#### Scenario: Registration or projection fails [photomerge_registration_error]

- **WHEN** a source cannot be connected by credible overlap or the selected projection is singular or cannot represent the proposed field
- **THEN** the job reports the failure and publishes no document

### Requirement: Editable panorama output

On success Photomerge SHALL open one new unsaved and modified 8-bit RGB
document with a filename-derived raster layer for every source. Closing it
SHALL invoke the normal save, discard or cancel flow. The canvas SHALL enclose
the union of the conservative outward-rounded warped layer bounds, including
content originally positioned at negative coordinates, with transparent
uncovered areas. With Blend Images Together on,
each layer SHALL have an editable raster seam mask that smooths overlap
transitions. Wherever just one warped source has coverage, its mask SHALL
fully reveal that source. Masking SHALL leave a visible source wherever any
warped layer covers the pixel and preserve transparent holes. With blending
off, the aligned layers SHALL retain their source coverage without generated
seam masks. The panorama SHALL have no flattened or merged overlay.

#### Scenario: Publish and reopen editable layers and masks [photomerge_output]

- **WHEN** a user runs a stitch with overlapping photos and uneven coverage, then saves the result as PSD and reopens it
- **THEN** one initially unsaved and modified document has one named layer per input, the union of the outward-rounded fixture bounds and transparent uncovered areas, and editable masks persist through reopening

#### Scenario: Optional blending [photomerge_blend]

- **WHEN** the same source list is stitched with blending on and off
- **THEN** the enabled result uses per-layer masks to smooth overlap while keeping unique coverage, the disabled result uses ordinary layer stacking, and neither has an overlay

#### Scenario: Closing a fresh panorama prompts to save [photomerge_close_dirty]

- **WHEN** a user closes a newly generated panorama and cancels the normal save prompt
- **THEN** the unsaved and modified panorama remains open with its layers and masks

### Requirement: Per-source lens corrections

Vignette Removal and Geometric Distortion Correction SHALL work independently
of layout and of each other. When requested and supported by the source's
metadata and installed lens profile, each selected correction SHALL apply
before feature matching and affect that source's output pixels. If a
correction cannot be applied, Photomerge SHALL report what was skipped and
continue stitching that input without the skipped correction.

#### Scenario: Independent corrections and profile misses [photomerge_lens]

- **WHEN** one source has a matching test profile and another has no profile, and the corrections are selected separately
- **THEN** the matching source shows the chosen correction before matching and in the output, and a notice identifies the uncorrected source

### Requirement: Bounded off-thread job and atomic publication

Photomerge SHALL perform source loading, registration, warping and masking on
a cancellable worker with progress. Each file SHALL be at most 32 MiB and
16 million decoded pixels with no side longer than 8192 pixels. All sources
together SHALL be at most 32 million decoded pixels. A folder scan SHALL examine no more than 4096 entries. Each
output side SHALL be at most 16384 pixels, canvas area at most 24 million pixels
and total warped layer-rectangle area at most 32 million pixels. Panorama
seam analysis SHALL use at most 1,000,000 cells. Photomerge SHALL reject jobs
that overflow, exceed any limit, require a peak working set above 512 MiB, or
cannot reserve the required working memory before the associated allocations.
On error, cancellation or teardown of the requesting window it SHALL publish
no document or file. Existing views and source files SHALL be preserved on
every outcome.

#### Scenario: Refuse unsafe input before decoding [photomerge_input_limits]

- **WHEN** the list or directory is oversized, a listed file is invalid, an input size or header dimension exceeds a limit, or the preflight memory reservation is refused
- **THEN** preflight reports the offending limit or source before decoding when detectable there, and any later decoder failure also prevents publication

#### Scenario: Refuse unsafe output before warping [photomerge_output_limits]

- **WHEN** planned bounds are non-finite, overflow, exceed the output-side, canvas-area or combined-layer limit, or fail memory admission, including a peak budget above 512 MiB
- **THEN** the job reports the refusal before allocating output planes and publishes no result

#### Scenario: Keep seam analysis within its budget [photomerge_seam_grid]

- **WHEN** seam analysis receives a canvas exceeding 1,000,000 pixels with source alpha holes and a one-pixel strip covered by a single source
- **THEN** the rounded grid uses at most 1,000,000 cells, full-resolution masks preserve the strip at its original warped alpha, and pixels without source coverage stay transparent

#### Scenario: Cancel before publication [photomerge_cancel]

- **WHEN** a user cancels the worker after it starts or while a completed result is queued for installation, or the requesting window closes before installation
- **THEN** progress stops, no document or file is created, and reserved working memory is released
