# Tasks

## 1. Regression sources

- [x] 1.1 Add and register `tst_rtl_interface_layout` and `tst_batch_run` cases covering every automated scenario in the test plan.

## 2. RTL behavior

- [x] 2.1 Apply layout direction from the actual installed catalog and preserve fallback and self-test behavior; verify import, fallback and self-test cases.
- [x] 2.2 Preserve canvas, ruler and scrollbar direction under mirrored chrome; verify chrome and canvas cases.
- [x] 2.3 Isolate mixed-direction filenames and measurements at presentation boundaries while preserving numeric locale; verify bidi and numeric cases.

## 3. Integration

- [x] 3.1 Run the planned Qt suites and project guards in the assigned build lane and perform the native RTL smoke checks.
- [x] 3.2 Review ROADMAP and PARITY, mark #1488 complete after bundled catalog coverage ships, and archive this change after verification.

## 4. Bundled RTL catalogs

- [x] 4.1 Ship `translations/pictura_ar.ts` and `translations/pictura_he.ts`, wire them into startup direction, Preferences, CMake, and the refresh script, and add Qt Test coverage.
