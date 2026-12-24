# Proposal

## Why

Issue #619 tracks the remaining Automate commands. PDF Presentation and Contact Sheet II are documented CS6 Core features but their command catalogue entries are disabled. They turn multiple images into an ordered PDF or one or more contact-sheet documents. This proposal covers only those two commands; Conditional Mode Change and scan splitting are independent work.

## What Changes

- Enable both File > Automate commands and provide their document-modal dialogs.
- Build an ordinary generic multi-page PDF from chosen files and open documents, retaining list order and duplicates. Offer a Presentation output mode with full-screen opening, optional timed advance and standard page transitions.
- Build contact-sheet documents from a folder, with document dimensions, resolution and mode; grid, placement, spacing, best-fit rotation, filename captions and flattening controls.
- Provide progress, cancellation, input and output errors, and atomic output where possible. Do not alter source documents.
- **Scoped decisions:** Loop After Last Page remains pending because ordinary PDF presentation entries have no portable document-level loop setting. Bridge input remains pending under the project’s Adobe Bridge non-goal. Both commands retain partial coverage.

## Capabilities

### New Capabilities

- `interop/presentation-and-contact-sheet`: source selection, dialogs, output and lifecycle of the two generators.

### Modified Capabilities

None.

## Impact

- `crates/pictura-script/src/command_catalogue/entries.rs`, catalogue golden files, and `crates/pictura-app/cpp/frame_commands.cpp`: command availability and handlers.
- Qt dialogs, source loading, progress and document creation in `crates/pictura-app`; explicitly register new C++ sources and Qt Test suites in their CMake fragments.
- PDF codec: `crates/pictura-codec/src/pdf/mod.rs::write_pdf_pages` already writes ordered flattened pages; the incremental writer will carry presentation fields into the catalog and page objects. Document rendering and type/layer creation are needed for sheets.
- Update ROADMAP.md and PARITY.md together when coverage ships; inspect the parity gap register and STATE at the milestone, subject to the docs-change authorization rule.
- No new dependency is proposed; determine whether existing PDF machinery supports every resolved presentation option before committing to that constraint.
