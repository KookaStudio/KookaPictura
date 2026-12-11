# Tasks

## 1. XMP layer properties

- [x] 1.1 `xmp::packet` writes the `photoshop:` description from an optional `PhotoshopXmp` (D1), never for PDF/A-1b (D2)
- [x] 1.2 `pdf/mod.rs` builds `PhotoshopXmp` when `/AdobePhotoshop` is written: mode and ICC description from the split data, type layers from the payload document
- [x] 1.3 Tests for every scenario, the corpus test self-skipping without `PICTURA_PDF_CORPUS`

## 2. Channels and other modes (waiting on owner references)

- [x] 2.1 Read the RGB + alpha and RGB + spot references; design and implement what they settle
- [x] 2.2 Read the Indexed, Duotone, Bitmap, and Multichannel references; design and implement what they settle

## 3. Trackers

- [ ] 3.1 `PARITY.md` P-FMT-10, `ROADMAP.md`, and `docs/dev/doc-code-parity-gaps.md` WF-2 (docs commit with `TASK-ALLOWS-DOCS`)
- [ ] 3.2 Archive the change
