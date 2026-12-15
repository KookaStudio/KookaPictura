# Tasks

## 1. Tests and test plan

- [x] 1.1 Write `test-plan.md` for every scenario in the deltas.
- [x] 1.2 Add codec tests for a past-prefix DNG, NEF and ARW in classic TIFF and BigTIFF, both byte orders, and for a table that runs past the prefix.
- [x] 1.3 Add the app test for `raw_sniff_path` on a pixels-first DNG.
- [x] 1.4 Add the Qt open test for a past-prefix DNG.

## 2. Codec

- [x] 2.1 Give `Tiff` a base offset and a `window` constructor for a slice read at an absolute offset.
- [x] 2.2 Add `raw_ifd0_past_prefix` and `sniff_raw_ifd0`, and export them.

## 3. Application

- [x] 3.1 Retry `raw_sniff_path` at IFD0 whenever the prefix sniff fails and the header parses.

## 4. Integration

- [x] 4.1 Run fmt, clippy, the codec and app tests, the Qt raw suite and the gates; archive the change.
