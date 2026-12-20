# Tasks

## 1. Coverage and layout format

- [x] 1.1 Add the Qt suite and Rust cases named in test-plan.md. Confirm every automated row names a case registered in its suite.
- [x] 1.2 Implement checked version 1 parsing, serialization, validation and physical-to-pixel geometry. Add grammar documentation and the copyable .kpl example to the public File menu reference. Verify valid round-trips and rejection in the layout cases.
- [x] 1.3 Add the native layout editor, preview, source chooser and per-region assignments. Verify controls, slot replacement and layout selection stability via the Qt cases.

## 2. Package generation

- [x] 2.1 Coordinate ownership of the shared loader, Contact Sheet renderer seams and command, existing open-jobs bridge and CMake registrations with the #619 lead. Preserve existing behavior when extracting region placement and prepared page installation. Validate against existing Contact Sheet fixtures and `package_geometry_and_color`.
- [x] 2.2 Consume only admitted JPEG and PNG sources through the shared loader. Account for all retained output, finishing and install allocations. Verify before-allocation refusal, single-source lifetime and reservation lifetime in `package_admits_source_and_retained_pages`.
- [x] 2.3 Create package pages with layer, label, profile, resolution and flatten settings, then hand off completed pages as a group. Verify physical geometry, modes and fallible profile/orientation handling in the planned cases. Compare layered and flat output and exercise close confirmation in the Qt suite.
- [ ] 2.4 Wire the progress and abort paths and enable the command after intake and handoff are bounded. Verify one page per folder file and cancellation, decode failure and second-view install failure with no partial tabs. Coordinate the public menu and scoped ROADMAP.md and PARITY.md changes.

## 3. Integration

- [ ] 3.1 After source work is complete, run the focused Rust and Qt suites and record the actual-size print scenario on the reviewer checklist.
