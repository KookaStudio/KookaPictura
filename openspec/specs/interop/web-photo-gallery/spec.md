# Web Photo Gallery Specification

## Purpose

Generate a portable HTML and JPEG gallery from local photographs for offline viewing or transfer to a static web host.

## Requirements

### Requirement: Gallery sources and settings

File ▸ Automate ▸ Web Photo Gallery SHALL open without an active document. The
dialog SHALL offer an ordered list of explicitly selected files or a single
nonrecursive folder, and an output path for a new folder under an existing
parent. Explicit inputs SHALL retain list order. Folder input SHALL include
visible regular JPEG and PNG files, with no symlink traversal, ordered by
lowercased Unicode filename and then original filename. It SHALL reject explicit
unsupported inputs and require 1–256 entries.

The dialog SHALL supply a title, optional banner subtitle, original Grid and
List styles, .html or .htm, optional image dimensions in markup, a longest side
for each JPEG size and JPEG quality. Defaults SHALL be Grid, .html, dimensions
on, 1600 px for large images, 240 px for thumbnails and JPEG quality 85. The
large-image side SHALL be 1–4096 px, the thumbnail side 1–1024 px and no larger
than the large-image side, and quality 1–100. Title and subtitle SHALL each
accept at most 256 Unicode characters.

#### Scenario: Gallery is available without a document [wpg_dialog]

- **WHEN** the menu command is invoked with all document tabs closed
- **THEN** the gallery configuration opens with the stated controls and defaults

#### Scenario: Source order determines gallery order [wpg_sources]

- **WHEN** files are arranged B then A, or a folder contains b.jpg, A.png, a nested photo, a hidden JPEG and a symlink
- **THEN** Files yields B/A and Folder yields A/b

#### Scenario: Invalid settings refuse export [wpg_settings]

- **WHEN** the source is empty or over the count limit, an explicit source is unsupported, the title is too long or image limits are invalid
- **THEN** the dialog identifies the rejected input or setting before staging output

### Requirement: Offline gallery output

The output SHALL have index.htm(l), one numbered HTML detail page per image in
pages/, and one numbered JPEG in each of images/ and thumbnails/ per image.
The selected extension applies to all HTML pages. The index SHALL link each
thumbnail to its detail page. Each detail page SHALL link Home, previous and
next where applicable, display the large image and offer a direct link to it.
Both styles SHALL preserve navigation and show the title and optional subtitle.
HTML SHALL use UTF-8. User text and visible source filenames SHALL be escaped
as text and attributes. Filenames SHALL never determine output names or URLs.
All linked resources SHALL be relative files within the gallery, with no
scripts, remote resources or network requirements.

Before resizing, apply all valid embedded EXIF orientations, including mirrored
ones, and use the embedded RGB or grayscale profile to render to sRGB. Untagged
sources SHALL be interpreted as sRGB. An invalid orientation or invalid or
unsupported profile SHALL be reported and SHALL abort the job before
publication. Both JPEGs SHALL preserve the oriented aspect ratio without
enlargement. Transparency SHALL flatten onto white. Freshly encoded JPEGs
SHALL omit source EXIF, IPTC and XMP data. The optional markup dimensions SHALL
describe the actual encoded dimensions.

#### Scenario: Both style and extension choices produce a linked gallery [wpg_tree]

- **WHEN** two images are exported in both Grid and List and in both extension choices
- **THEN** the root, image and thumbnail files and detail pages are present, relative links resolve locally at both ends of the list, and the chosen styles differ in index layout

#### Scenario: Unicode and HTML-looking text stay visible and inert [wpg_escape]

- **WHEN** a title, subtitle or filename contains non-ASCII text and HTML metacharacters
- **THEN** the UTF-8 documents display the original text without interpreting it as markup, and numbered relative paths stay independent of user text

#### Scenario: JPEGs are web-sized and omit source metadata [wpg_jpeg]

- **WHEN** tagged RGB and grayscale sources, transparent pixels, EXIF-rotated and mirrored sources, and a small source are exported at two sizes
- **THEN** the JPEGs follow the sRGB, orientation, matte, dimensions and metadata rules, and the small image is never enlarged

#### Scenario: An unusable embedded profile or orientation is refused [wpg_bad_metadata]

- **WHEN** a source contains an invalid orientation or a malformed or unsupported color profile
- **THEN** the job identifies the input and publishes no gallery

### Requirement: Bounded gallery publication

The job SHALL refuse unsupported or corrupt inputs, sources over 32 MiB, 16 million
pixels or 8192 pixels on either side, and output over 1 GiB in total. It SHALL check source
and working allocation sizes before bulk work, hold at most one decoded input
and one JPEG encoding operation at a time, and refuse a job if admission
fails. It SHALL report progress and check cancellation between inputs and
before publication. Output SHALL appear only after the full gallery is ready.
An existing destination of any kind SHALL be preserved and reported as a
conflict, including one created during export. A handled cancellation or
failure SHALL clean up the staging tree, preserve existing destinations and
leave sources and open documents unchanged.

#### Scenario: Resource limits abort before publication [wpg_limits]

- **WHEN** source limits are exceeded or size arithmetic, admission or the total-output limit refuses the job
- **THEN** the job reports the cause, stops work and publishes no gallery

#### Scenario: Failure cancellation and destination collisions preserve data [wpg_cancel]

- **WHEN** an input is corrupt, a write fails, cancellation occurs during work or a destination already exists at publication
- **THEN** no partial gallery replaces the destination, temporary output is removed and sources remain unchanged

#### Scenario: The gallery opens locally in a browser [wpg_browser]

- **WHEN** the exported index is opened from disk with networking disabled
- **THEN** keyboard navigation reaches thumbnails, detail navigation and large-image JPEG links in both styles
