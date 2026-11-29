# Tasks

## 1. Pointer interaction

- [x] 1.1 Add focused GUI regressions for independent dragging, the 3/4-pixel proximity boundary, narrow-width rounding, reversal, Alt recovery and overlapping black/white hit targets.
- [x] 1.2 Use press-time geometry to select drag behavior and resolve overlapping black/white hit targets while preserving same-pointer ties and endpoint constraints.
- [x] 1.3 Verify the focused Layer Style regressions in Docker.

Mac Docker verified `67c061cde4e20318697335c2a00059d488602357` against master `8b7f8f393587896a3e359ee7b610395bafb348de`. Seven Qt suites passed. The checksum-verified package passed 466 headless checks with one GPU check skipped.
