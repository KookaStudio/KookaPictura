# Tasks: gray-spot-working-profiles

## 1. Colour and codec engine

- [x] 1.1 `pictura-color`: dot-gain lookup from a Spot profile, gray → sRGB lookup from a Gray profile
- [x] 1.2 `pictura-codec`: working-space registry (`set_working_spaces`, readers), identity by default
- [x] 1.3 `pictura-codec`: `OpenOptions` per-model policies and `working_gray`; Gray open pass (Preserve/Convert/Off, 8 and 16 bit)
- [x] 1.4 `pictura-codec`: `buffer_to_srgb` Grayscale branch
- [x] 1.5 `pictura-codec`: `assign_gray_profile`, `convert_gray_document_with`
- [x] 1.6 `pictura-codec`: dot gain in `multichannel_preview` and the PDF Duotone/spot lookups
- [x] 1.7 `pictura-app`: profile probe compares a Gray profile with the working Gray

## 2. Render

- [x] 2.1 `convert_mode_with_profiles` takes `working_gray`; RGB ↔ Gray through profiles, luma/replication otherwise; update callers

## 3. Application

- [x] 3.1 Open paths (PSD, raster, JPEG 2000/AVIF, revert) pass per-model policies, working Gray; override replaces the file model's policy
- [x] 3.2 `set_color_settings_profiles` registers working Gray and Spot
- [x] 3.3 Image > Mode passes the working Gray
- [x] 3.4 Assign/Convert bridges by catalogue id for Grayscale; preview
- [x] 3.5 `ProfileDialog` lists Gray profiles for Grayscale; menu enablement; probe passes the working spaces

## 4. Tests, trackers, archive

- [x] 4.1 Tests for every test-plan row
- [x] 4.2 `PARITY.md`, `ROADMAP.md`, `docs/dev/doc-code-parity-gaps.md` (`IMG-17`)
- [x] 4.3 Validate and archive the change
