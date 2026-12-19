# interop/web-slice-export Specification

## Purpose

Write a sliced document for the web: one image per resolved slice, plus the
HTML table or CSS layout that reassembles those images at their original
positions, through the Save Optimized As format choice.

## Requirements

### Requirement: Slice images

When Save for Web is confirmed on a document that has at least one user slice,
the system SHALL resolve the user slices into non-overlapping export cells with
`pictura_render::resolve_export_slices`: later-created slices in
`Document::slices` order own any overlap, the remainder of an earlier rectangle
is split into rectangles, and auto slices fill the rest. The canvas overlay
SHALL keep the overlapping `resolve_slices` result unchanged.

The system SHALL write one image per resolved slice, user and auto, cropped from
the composite at the Image Size dimensions and encoded with the slice's options or the active pane's fallback. A slice whose width or height is zero after Image Size
scaling SHALL be omitted from both the images and the layout, and the remaining
slices SHALL still cover the canvas for All Slices. An unnamed slice with default file naming SHALL be named
`<document>_NN.<ext>`, where `NN` is the slice's reading-order number
zero-padded to at least two digits, and by default SHALL be written into an `images/`
subfolder beside the chosen output path. A slice's rect edges SHALL scale with
Image Size so adjacent slices keep their shared edges. A document with no user
slices SHALL keep the existing single-image Save behaviour.

#### Scenario: Two slices write two cropped images [slice-images]

- **WHEN** a 64 x 48 document with two user slices is saved as GIF with HTML and Images
- **THEN** `images/<document>_01.gif` and `images/<document>_02.gif` are written, each decodes to its slice's width and height, and each holds the matching region of the composite

#### Scenario: Overlapping slices export disjointly [slice-overlap]

- **WHEN** a document with two overlapping user slices is saved with HTML and Images
- **THEN** the written images do not overlap, together they cover the canvas, and the later-created slice owns the overlapping region

#### Scenario: Image Size scales the slices [slice-images-size]

- **WHEN** the same document is halved through Image Size and saved
- **THEN** every non-zero slice image is half its previous width and height, rounded, zero-area slices are omitted from the images and layout, and the remaining slices still cover the 32 x 24 canvas without gaps

### Requirement: HTML table reassembly

The HTML and Images and HTML Only formats SHALL write an HTML file beside the
images whose body, with default settings and All Slices, holds a `<table id="Table_01">` of exactly the non-zero
export cells: one `<td>` per non-zero slice, with `colspan` and `rowspan` when
the slice spans several columns or rows, containing an `<img
src="images/<name>" width=W height=H alt="">`. The file SHALL use UTF-8, a
`<title>` naming the document, the Content-Type meta tag, zero body margins,
and Save for Web Slices comments around the table. Text and attribute values
SHALL be HTML-escaped (`&`, `<`, `>`, `"`), image paths SHALL be URL-encoded,
and CSS ids SHALL replace every character outside `[A-Za-z0-9_-]` with `_`, and
a sanitized id that starts with a digit SHALL be prefixed with `s_`. The
rendered table SHALL occupy the optimised canvas exactly with no gaps or
overlaps.

#### Scenario: The table reassembles a jigsaw [slice-html-table]

- **WHEN** a 4 x 4-slice grid with an L-shaped arrangement of rectangular slices (one tall slice spanning two rows plus two short ones) is exported as HTML
- **THEN** the table's cells plus their spans cover the canvas rectangle exactly, and every image path names a file written beside the HTML

#### Scenario: Names and paths are escaped [slice-html-escape]

- **WHEN** a document whose name contains `&"<>` is saved as HTML with HTML and Images
- **THEN** the title and attribute values escape `&`, `<`, `>`, and `"`, image paths are URL-encoded, and CSS ids replace other characters with `_` (prefixing a digit-leading id with `s_`)

#### Scenario: HTML Only writes no images [slice-html-only]

- **WHEN** the same document is saved with Format HTML Only
- **THEN** the HTML file is written with the same table and image paths, and no `images/` files are created

### Requirement: CSS layout

The HTML and Images and HTML Only formats SHALL also offer a CSS layout that
emits a positioned wrapper `<div id="Table_01">` with `position:relative` and,
for each non-zero slice, an absolutely positioned `<div>` at the slice's left,
top, width, and height holding the same `<img>`. With default CSS output the positioning rules SHALL
appear in a `<style>` block in the document head, keyed by the slice names, and
the images, comments, title, and charset SHALL match the table format. Text and
attribute values SHALL be HTML-escaped, image paths URL-encoded, and CSS ids
sanitized as in the table format.

#### Scenario: CSS places every slice [slice-css]

- **WHEN** a sliced document is exported with the CSS layout
- **THEN** the HTML contains no table, one positioned div per non-zero slice whose left/top/width/height equal the slice rect, and each img path names the written slice image

### Requirement: Save Optimized As output choice

On Save, a document with user slices SHALL open Save Optimized As offering a
file name, Format = HTML and Images, Images Only, or HTML Only, Slices = All Slices or Selected Slices, and Layout = Table or CSS.
Selected Slices SHALL be unavailable when the export selection is empty. HTML and Images SHALL write the HTML file
and the slice images; Images Only SHALL write the slice images without an HTML
file; HTML Only SHALL write the HTML file without images. The chosen file name
SHALL name the HTML file in the HTML formats and supply the `<document>` prefix
for default slice file names. Cancelling SHALL write nothing. These choices SHALL
NOT change the document, its path, its modified state, or its history.

#### Scenario: The three formats write the right files [slice-save-formats]

- **WHEN** a sliced document is saved as HTML and Images, then as Images Only, then as HTML Only
- **THEN** the first writes an HTML file and the slice images, the second writes only the slice images, and the third writes only the HTML file

#### Scenario: Cancelling writes nothing [slice-save-cancel]

- **WHEN** Save Optimized As is cancelled
- **THEN** no file is written and the document's pixels, path, modified state, and history are unchanged

#### Scenario: An unsliced document keeps the image save [slice-unsliced]

- **WHEN** a document with no user slices is saved
- **THEN** one optimised image is written at the chosen path and no HTML file or images folder is created

### Requirement: Selected Slices filters output and preserves placement

Selected Slices SHALL write images only for selected non-empty cells and
SHALL emit markup for those images only. The output layout SHALL retain their
canvas positions with empty gaps where slices were omitted. The All Slices
choice SHALL continue to write all non-empty cells.

#### Scenario: Selected Slices writes only the selected cells [sfw_slice_selected]
- **WHEN** some but not all slices are selected and Selected Slices is saved
- **THEN** the export emits only the corresponding image files and references, retaining their positions

### Requirement: PSD slice metadata feeds export

Save for Web SHALL consume names, URLs and alt text from PSD/PSB slice resource
1050 and from the document's shared slice records. Edited slices SHALL save
back to the resource while preserving unrelated fields. An edit that cannot
be written without losing an unsupported extension SHALL fail explicitly.
Unedited resource bytes SHALL remain intact. The slice
name SHALL supply the image filename unless explicit file naming overrides it.
HTML SHALL use escaped alt text and link attributes, suppress executable URL
schemes, and path collisions
SHALL produce distinct filenames.

#### Scenario: PSD slice metadata survives a save and reopen [sfw_slice_resource]
- **WHEN** a version 6 or descriptor-based resource describes a user slice with metadata and the PSD is reopened after saving
- **THEN** the rect, name, URL and alt text are available to export; unedited resource bytes are retained

#### Scenario: PSD extensions survive an edit or block it without data loss [sfw_slice_resource_extensions]
- **WHEN** a recognized slice with unrelated descriptor fields is edited, or editing is attempted on a slice with an unsupported extension
- **THEN** the recognized resource keeps those fields and the unsupported edit fails without replacing the input

#### Scenario: Metadata is emitted with safe output names [sfw_slice_metadata]
- **WHEN** two slices have the same custom name containing punctuation and one carries link and alt text
- **THEN** their files are distinct children of the export folder, image references match and the link and alt attributes are escaped

### Requirement: Output settings can be saved and restored

Output Settings SHALL expose HTML, Slices, Background, and Saving Files
settings. It SHALL be possible to save a settings file, load it later, and use
restored settings for an export. The dialog SHALL remember accepted settings
and handle a malformed settings file without replacing current values. HTML
formatting, table/CSS reference form, background appearance, and file naming
and image location SHALL affect emitted output:

- HTML options SHALL control XHTML, tag and attribute case, indentation, line
  endings, comments, optional empty alt attributes, quoting, explicit closing
  tags, and zero body margins. Encoding SHALL stay UTF-8. XHTML SHALL require
  lower case, quoting, and closing void tags.
- Slices options SHALL control Table/CSS, table empty cells (GIF with image or
  cell dimensions, or NoWrap with cell dimensions), cell dimensions (Always,
  Never, Auto), and spacer cells (Auto, Auto Bottom, Always, Always Bottom,
  Never). CSS SHALL offer ID, inline or class references. Default slice
  naming SHALL accept the document name, slice word, number or letter,
  creation date, and literal separators.
- Background options SHALL control page background colour and image and
  whether the optimized image is displayed once or tiled as a background.
- Saving Files options SHALL control names from document and slice names,
  creation date, slice number, separators and extension, filename
  compatibility for Windows/Mac/Unix, the images subfolder, and optional
  copying of the configured background image.

Naming and background copying SHALL remain scoped to the chosen export
destination. Rollover options require a rollover authoring feature.

#### Scenario: Restored output settings affect the export [sfw_output_restore]
- **WHEN** the user saves non-default output settings, changes them, and loads the saved file
- **THEN** HTML and image output use the restored layout, formatting, background, filenames and image folder

#### Scenario: HTML switches control serialized markup [sfw_output_html]
- **WHEN** formatting controls are varied for ordinary markup and for XHTML
- **THEN** tag case, attributes, indentation, line endings, comments and margins reflect the controls, and XHTML uses conforming casing, quoting and closing syntax

#### Scenario: Table and CSS options change the exported layout [sfw_output_layout]
- **WHEN** a layout contains gaps and the cell and spacer options are varied, then each CSS reference mode is exported
- **THEN** empty cells and spacers obey the settings, and CSS emits an ID rule, inline style or class rule as selected

#### Scenario: Background and naming options change files and references [sfw_output_paths]
- **WHEN** output uses a custom filename template, compatibility setting, image folder and background copied from disk
- **THEN** names satisfy the chosen rules, paths reference the emitted files, and the HTML uses the requested page background

#### Scenario: Invalid output settings keep the current values [sfw_output_invalid]
- **WHEN** a malformed or unsupported settings file is opened
- **THEN** the dialog keeps its previous values and reports the import failure

### Requirement: Slice export preserves existing files

The exporter SHALL derive each image filename by resolving naming collisions across the complete export layout before filtering to Selected Slices. The exporter SHALL obtain confirmation before replacing any existing output file and SHALL leave every output file untouched when the replacement is declined.

#### Scenario: Subset exports preserve duplicate names without overwrites [sfw_share_export_folder]
- **WHEN** two selected-slice exports in a shared destination select different slices with the same custom name and format
- **THEN** each HTML file refers to a distinct image and exporting the second slice preserves the first image

#### Scenario: Declining a replacement preserves the destination [sfw_decline_replacement]
- **WHEN** any planned output file exists and the user declines replacement
- **THEN** existing files remain intact and the export creates no additional files
