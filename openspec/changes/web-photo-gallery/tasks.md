# Tasks

## 1. Coverage and shared intake

- [x] 1.1 Add the Qt suite and Rust cases named in test-plan.md. Confirm every automated row names a case registered in its suite.
- [x] 1.2 Coordinate ownership of the shared loader and existing web bridge, registry, build and test registrations with the #619 lead. Record the retained byte bound for each input path and cover rejection before bulk allocation in `gallery_enforces_resource_limits`.
- [x] 1.3 Add bounded source collection and the Qt dialog settings. Cover dialog defaults, selection order and invalid settings with the planned Qt cases.

## 2. HTML/JPEG generation and publication

- [x] 2.1 Write the original templates and escaped local HTML tree. Cover both extensions, styles and all navigation and text in the two template cases.
- [x] 2.2 Use the bounded input and export path to render, size and encode both JPEGs in sequence. Verify fallible RGB and grayscale profile conversion, rotated and mirrored EXIF, matte, dimensions and retained limits in the planned Rust cases.
- [x] 2.3 Add private directory staging, capped writes, progress and cancellation, and exclusive publication. Verify cleanup and concurrent destination creation in `gallery_aborts_without_clobbering`.
- [ ] 2.4 Wire the enabled command once both input paths and publication are bounded. Update the public File menu reference and coordinate ROADMAP.md and PARITY.md updates that describe the shipped scope. Verify the catalogue ID and public menu reference agree.

## 3. Integration

- [ ] 3.1 After source work is complete, run the focused Rust and Qt suites and run the offline browser checklist in test-plan.md before calling the command runnable.
