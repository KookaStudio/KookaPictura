## ADDED Requirements

### Requirement: Build and packaging architecture is traceable

The documentation corpus SHALL identify build and packaging as ARCH-014,
resolve references to that contract and describe Linux delivery using evidence
from the repository.

#### Scenario: Follow the architecture references [dc_build_links]

- **WHEN** a reader follows build dependencies from the index, traceability matrix or feature drafts
- **THEN** they reach `docs/01-architecture/build-and-packaging.md` under ARCH-014 and can distinguish the unassigned ARCH-012 slot

#### Scenario: Review Linux packaging decisions [dc_build_evidence]

- **WHEN** a maintainer compares ARCH-014 to the build files and release jobs
- **THEN** the contract identifies development and release linkage, package formats, storage boundaries and package checks with sources
