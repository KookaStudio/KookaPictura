# Proposal: psd-color-samplers

## Why

Issue #1969 (child of #516, parity gap PAN-8): CS6 saves color samplers in the
image, so they "survive close/reopen" (`docs/02-ui-ux/panels/info-panel.md`
acceptance criterion 7, `docs/07-color-painting/histogram-and-info.md`). Kooka
Pictura keeps samplers only in memory. An opened PSD's sampler resources are
preserved byte for byte, but they are never decoded into the document, and
edited samplers are never written back. Each sampler's Info readout colour
space and depth are panel-session state that is lost on close.

## What Changes

- **Read.** Opening a PSD/PSB decodes the color-samplers resource (1073,
  version 3), or the legacy resource (1038) when 1073 is absent, into the
  document's samplers: position, readout colour space, and readout depth. The
  first four records become the document's samplers (the CS6 cap).
- **Write.** Saving writes both resources from the document's samplers at
  their pixel centres. A document whose samplers still match the stored
  resource keeps its original bytes. Records beyond the first four, written by
  later Photoshop versions that allow ten, are written back unchanged after the
  document's samplers. A document with no samplers writes neither resource.
- **Info panel.** A sampler's readout colour space and depth become sampler
  data: they follow the sampler when deletion renumbers the samplers, start as
  Actual Color at 8-bit for a new sampler, and round-trip through the PSD. This
  replaces the panel-session slot settings of the
  `Per-sampler supported colour modes and depths` requirement.
- **Docs.** The resource layout settles the "sampler PSD serialization keys"
  open question in the Info panel and Histogram/Info specs (a separate
  `TASK-ALLOWS-DOCS` commit).

Sample size is not part of this change: Photoshop stores none per sampler, and
every sampler reads with the live Sample Size setting. Averaging is #1970.

## Capabilities

### New Capabilities

- `codec/psd-color-sampler-resources`: the color-samplers image resources 1073
  and 1038.

### Modified Capabilities

- `ui/info-histogram-panel`: `Per-sampler supported colour modes and depths`
  makes the readout colour space and depth per-sampler document data.

## Impact

- `pictura-core`: `Marker` gains the sampler's readout colour space and depth;
  `Annotations` setters for them.
- `pictura-codec`: new `color_sampler_resources.rs`, hooked into
  `resolve_document_resources` and the PSD write resource chain.
- `pictura-app` (Rust): `cxxqt_object/annotations` gains
  `sampler_readout` / `set_sampler_readout`.
- `pictura-app` (C++): `InfoPanel` reads and writes each sampler's mode and
  depth through the document instead of per-slot fields.
- No new dependencies.

## Provenance

The layout is from lawful black-box observation of PSDs saved by Photoshop CC
2015 (16.0.0) on the maintainer's machine, cross-checked against the
colour-space IDs in Adobe's public PSD file-format specification. Those files
are a local reference only and are not committed (CONTRIBUTING "Assets"). The
CS6 layout is assumed to match CC 2015 and is marked approximated. Open
questions (`ponytail:`): the meaning of each 1073 record's leading 16-bit
field (always 14 in every observed file, written as 14), and why an HSB sampler
set to 16-bit saved depth 8.
