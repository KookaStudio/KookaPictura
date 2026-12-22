# Tasks

## 1. Tests

- [x] 1.1 Add the tests in `test-plan.md`

## 2. Filter availability

- [x] 2.1 Check channel presence from layer metadata in `apply_image_native`
- [x] 2.2 Use the metadata check in the configured-auto and native Shadows/Highlights grayscale checks

## 3. Histogram

- [x] 3.1 Add a cached-only level snapshot that never builds missing tiles
- [x] 3.2 Use the cached-only snapshot in `histogram_start` and let the worker fold missing tiles when it is absent

## 4. Evidence

- [x] 4.1 Profile the world-map brush release before/after and fill the proposal measurements
