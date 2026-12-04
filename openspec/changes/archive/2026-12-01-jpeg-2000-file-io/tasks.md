# Tasks

## 1. Coverage

- [x] 1.1 Add fixture-backed codec tests for supported JP2 and J2K layouts, unsafe and unsupported input, lossless save, flattening, and guarded destination preservation, as named in the test plan.
- [x] 1.2 Add application import and save workflow tests and the image-import regression tests named in the test plan; retain the existing PDF JPEG 2000 and PICT tests.

## 2. Implementation

- [x] 2.1 Implement bounded standalone JPEG 2000 decode and encode; verify the codec tests cover supported formats and refusal.
- [x] 2.2 Route import and Save As through the codec, expose suffixes and filters, and verify application workflow coverage.
- [x] 2.3 Update ROADMAP and PARITY with supported scope and archive the change after review.

The tests and validation gates remain unrun by request; the archive uses `--no-validate` pending the assigned verification slot.
