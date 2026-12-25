# Tasks

## 1. Capture conversion behaviour

- [x] 1.1 Write `lab_reference_white_round_trips` and `match_color_preserves_d65_transfer` with independent reference values and fixed transfer bytes from the current D65 calculation.
- [x] 1.2 Write `cylindrical_models_preserve_rgb` covering both precision paths, hue wrap, magenta and grey round trips.
- [x] 1.3 Write `rec601_preserves_sample_scale` and `rec601_rounds_byte_samples` with fractional and boundary samples. Check that every test-plan row has a named test.

## 2. Share scalar conversions

- [x] 2.1 Expose documented white-point-aware Lab conversions in color. Retain D50 wrappers, migrate Match Color to explicit D65, and remove private matrices. Check both reference tests and the existing Little CMS comparison.
- [x] 2.2 Move HSL and HSV helpers to color, document scales, wire select and paint dependencies and update adjust, HDR toning, Color Range and brush dynamics. Check the cylindrical model tests and existing operation tests.
- [x] 2.3 Centralize Rec.601 coefficients and document scale and rounding. Migrate matching adjust, filter, photorust, paint, core, render and codec paths. Check the luma tests and review remaining coefficients for distinct weighting policies.

## 3. Integration

- [x] 3.1 After implementation, run the budgeted color, core, adjust, filters, select and paint suites and confirm unchanged goldens.
- [x] 3.2 Review tracker impact, archive the completed change and run strict OpenSpec validation and the test-plan guard.
