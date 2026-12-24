# PDF Presentation and Contact Sheet II Specification

## Purpose

Create ordered multipage PDFs, full-screen PDF presentations, and printable contact sheets from bounded photo sources.

## Requirements

### Requirement: Automate command entry points
The application SHALL expose PDF Presentation and Contact Sheet II through File > Automate and open a document-modal dialog for each command.

#### Scenario: Open each generator
- **WHEN** the user invokes either command
- **THEN** its corresponding dialog opens without requiring an active document

### Requirement: PDF presentation sources and ordering
The PDF Presentation dialog SHALL accept chosen files and open documents within the practical PDF source limits, and SHALL allow entries to be reordered and duplicated. Output SHALL retain list order and duplicates. Unsupported inputs SHALL be identified and refused without modifying sources or publishing output; broader format and composite coverage remains incomplete under #619.

#### Scenario: Reordered duplicate pages
- **GIVEN** distinguishable sources A and B
- **WHEN** the user arranges the list B, A, B and generates a PDF
- **THEN** its three pages represent B, A, B in that order

#### Scenario: PDF Browse lists supported formats [pdf_browse_supported_formats]
- **WHEN** the user opens Browse in PDF Presentation
- **THEN** the chooser offers PNG and JPEG files using the suffixes accepted by the PDF job

#### Scenario: Open document source
- **GIVEN** an open document with unsaved edits
- **WHEN** it is added to a presentation and exported
- **THEN** the page reflects its current composite and the document remains unchanged

### Requirement: PDF Presentation dialog controls

The PDF Presentation dialog SHALL place Source Files beside Output Options and Presentation Options. Output Options SHALL offer exclusive Multi-Page Document and Presentation radio choices. The dialog SHALL expose Save and Cancel and SHALL disable Save while its source list is empty.

#### Scenario: PDF Presentation layout and Save availability [pdf_layout_save]
- **WHEN** the dialog opens and the user adds or removes sources
- **THEN** the source group appears beside the two options groups, the two modes are exclusive, and Save is available while source rows exist

#### Scenario: Edit presentation source order [pdf_layout_edit_sources]
- **WHEN** the user duplicates or removes selected rows, sorts by name, or reorders the rows by dragging or using the move buttons
- **THEN** the export source list reflects the visible row order and retains the remaining duplicate rows

#### Scenario: Toggle open presentation sources [pdf_layout_open_files]
- **WHEN** the user checks and clears Add Open Files with both disk files and open views available
- **THEN** checking adds the open views as live sources, and clearing removes those rows, including their duplicates, while retaining disk sources

### Requirement: Practical PDF source limits
The application SHALL accept PNG and JPEG files no larger than 32 MiB and RGB or grayscale 8-bit open documents with at most one plain pixel layer. Each source SHALL be no larger than 8192 pixels per side or 16,000,000 pixels in total. The PDF job SHALL reserve the checked practical per-page working-set estimate before loading or snapshotting, retain that reservation until the page is released, and enforce the project codec budget and decoded dimensions. These limits are a practical working-set policy and do not assert a formal bound on third-party allocations.

#### Scenario: PDF source limits and unsupported inputs
- **GIVEN** an eligible small PNG, JPEG or plain open document and an unsupported format, oversized source or complex open document
- **WHEN** each source is submitted
- **THEN** eligible sources proceed and every unsupported or oversized source is reported without publishing a partial destination

#### Scenario: Open PDF source excludes unrelated metadata
- **GIVEN** an eligible open document with large unrelated metadata or a working profile or image-resource section larger than 1 MiB
- **WHEN** the job snapshots the document after admission
- **THEN** it copies only the rendered composite, dimensions, resolution and supported working profile, and refuses an oversized profile or image-resource section

#### Scenario: PDF source metadata and orientation
- **GIVEN** a PNG or JPEG with valid orientation and color metadata, an embedded ICC profile exceeding 1 MiB, or more than 1 MiB of unrelated metadata
- **WHEN** it is included in a PDF presentation
- **THEN** the eligible image is oriented and color-managed according to the current policy, an oversized or invalid ICC profile is reported and refused, and unrelated metadata is discarded without rejecting the image

#### Scenario: PDF destination aliases a source
- **GIVEN** an output path that is the same file as a selected source through a direct path, symbolic link or hard link
- **WHEN** the job starts or the destination becomes an alias before publication
- **THEN** the job refuses replacement and preserves the source bytes

#### Scenario: Suffixless save confirms the final destination [pdf_confirm_final_suffix]
- **GIVEN** a PDF already exists at the intended destination
- **WHEN** the user enters its filename without the suffix in the Save dialog
- **THEN** the dialog asks to replace the resolved `.pdf` path and declining preserves that file

#### Scenario: PDF page reservation lifetime
- **WHEN** an eligible page is admitted, loaded and encoded, or its job fails or is cancelled
- **THEN** its governor reservation is held while its source and page are live and is released on completion, failure or cancellation

### Requirement: Ordinary multipage PDF output
The application SHALL produce a generic multipage PDF and SHALL reopen its pages through the normal rasterizing import path. Multi-Page Document SHALL remain the default and SHALL emit no slideshow catalog or page entries.

#### Scenario: Multipage PDF reopens
- **WHEN** the user saves a multipage presentation and opens its PDF
- **THEN** the import path offers its pages and opens selected pages as rasterized documents

#### Scenario: PDF page and memory limits
- **GIVEN** 500 valid small pages
- **THEN** the generated PDF contains all 500 pages
- **WHEN** the list is empty, exceeds 500 entries, or its practical working-set reservation is refused
- **THEN** the job is rejected with a diagnostic before output is committed and without truncating the list

#### Scenario: PDF output byte limit
- **WHEN** writing the next PDF bytes would exceed 9,999,999,999 bytes or the output offset arithmetic overflows
- **THEN** the job stops before that write and preserves any existing destination

#### Scenario: PDF admission and bounded retention
- **WHEN** checked working-set arithmetic overflows or page reservation fails
- **THEN** the job stops before allocating that page and reports the error, retaining at most one source and rendered page at a time

#### Scenario: Cancel during PDF encoding
- **GIVEN** an existing PDF destination and an encoding operation in progress
- **WHEN** cancellation is requested during a page encode
- **THEN** the job stops after that encode, before committing, and preserves the existing destination

### Requirement: Full-screen PDF presentation
The dialog SHALL provide a Presentation output mode with manual or timed advance and transition selection. Presentation SHALL request full-screen opening and use native PDF page duration and transition entries. The default SHALL be manual advance. Enabling timed advance SHALL offer a default of 5 seconds and accept whole seconds from 1 through 300. Transition SHALL default to None and offer Dissolve, Wipe Left to Right, Vertical Blinds, and Box In. Animated effects SHALL request one second. Loop After Last Page remains pending. Playback depends on the viewer.

#### Scenario: PDF presentation controls follow the selected output mode [pdf_presentation_controls]
- **WHEN** the dialog opens and the user switches between Multi-Page Document and Presentation
- **THEN** timing and transition controls are enabled only for Presentation, and the interval is editable only with timed advance enabled
- **AND** defaults are manual advance, 5 seconds when enabled, and the None transition

#### Scenario: Presentation saves native PDF fields [pdf_presentation_fields]
- **WHEN** the user exports a Presentation with timed advance and an animated transition
- **THEN** the catalog requests full-screen opening and each page records the chosen delay and transition
- **AND** manual advance omits page duration and None requests immediate replacement

#### Scenario: Invalid presentation options preserve the destination [pdf_presentation_invalid]
- **WHEN** the worker receives an invalid advance interval or unknown transition code
- **THEN** it refuses the request before replacing the destination

#### Scenario: PDF viewer plays a timed transition [pdf_presentation_playback]
- **WHEN** the user opens a timed Presentation in a reader that honors full-screen and page-presentation settings
- **THEN** the reader can open the document in full screen and advance with the selected transition and delay

### Requirement: Contact sheet source and document settings
Contact Sheet II SHALL accept a folder and SHALL provide document width, height, resolution, mode and Flatten All Layers controls.

#### Scenario: Folder produces sheet documents
- **GIVEN** a folder with more images than fit in the selected grid
- **WHEN** the user generates contact sheets
- **THEN** all selected images appear across sheets of the chosen dimensions, resolution and mode

#### Scenario: Source orientation
- **GIVEN** JPEG sources carrying rotated or mirrored EXIF orientation
- **WHEN** sheets are generated
- **THEN** each thumbnail is oriented before fit and placement

### Requirement: Thumbnail grid and captions
Contact Sheet II SHALL provide rows, columns, across/down placement, automatic or manual horizontal and vertical spacing, Rotate For Best Fit, and filename captions with font and size. Thumbnails SHALL be scaled to their cells; unflattened output SHALL retain thumbnail and caption layers, and flattened output SHALL contain the composited result.

#### Scenario: Grid order and spacing
- **GIVEN** identifiable images and a grid with specified rows and columns
- **WHEN** the user generates sheets using across or down placement and automatic or manual spacing
- **THEN** images occupy the corresponding ordered cells with the selected spacing

#### Scenario: Best fit rotation
- **GIVEN** an image and a cell whose orientations differ
- **WHEN** Rotate For Best Fit is enabled
- **THEN** the image is rotated when that produces a better fit according to the resolved geometry rules

#### Scenario: Captions and flattening
- **GIVEN** filename captions with a chosen font and size
- **WHEN** sheets are generated with flattening off and on
- **THEN** unflattened sheets have thumbnail and filename caption layers, and flattened sheets contain the corresponding composite

#### Scenario: Folder ordering and invalid inputs
- **GIVEN** a folder with supported files of distinguishable names or an unreadable supported file
- **WHEN** the user starts a sheet job
- **THEN** readable files follow the proposed deterministic filename order, while an unreadable input aborts with a diagnostic and no published sheets

#### Scenario: Contact Sheet discovers supported filenames [sheet_folder_supported_formats]
- **GIVEN** a folder contains eligible PNG or JPEG files alongside files with unsupported suffixes
- **WHEN** the user generates a contact sheet from the folder
- **THEN** the job includes the eligible PNG and JPEG files and ignores files with unsupported suffixes

#### Scenario: Reject invalid sheet geometry
- **WHEN** dimensions, resolution, grid counts or spacing cannot produce positive usable cells
- **THEN** the dialog rejects the settings before creating sheets

### Requirement: Generator lifecycle
The application SHALL report progress and errors, allow cancellation, preserve source documents, and avoid partial destination files where atomic replacement is possible.

#### Scenario: Cancel or fail a job
- **GIVEN** an active generator job or an unwritable destination
- **WHEN** the user cancels or the write fails
- **THEN** the job reports its outcome, leaves source documents unchanged, and leaves no partial destination where atomic replacement is possible

#### Scenario: Cancel contact-sheet creation
- **GIVEN** an active folder contact-sheet job with multiple pages
- **WHEN** the user cancels before publication
- **THEN** the job reports cancellation, publishes no sheets and leaves source documents unchanged

### Requirement: Contact-sheet resource admission
The contact-sheet job SHALL accept PNG and JPEG sources of at most 32 MiB, 16 million pixels and 8192 pixels per side, and SHALL reject other formats. It SHALL cap jobs at 100 inputs, 16 pages, 50 cells per page, and 4 million pixels per page, and SHALL refuse a folder after 10,000 scanned directory entries or 101 eligible inputs. It SHALL use checked estimates, retain a governor reservation for staged pages through publication or discard, and retain each source reservation through insertion. Unsupported inputs, overflow, and admission refusal SHALL report a diagnostic without publishing sheets.

#### Scenario: Contact-sheet limits and retained reservation
- **WHEN** a job exceeds a source or output limit, encounters an unsupported input, overflows its estimate, or is refused by the memory governor
- **THEN** it reports the failure and publishes no sheets
- **WHEN** a job is admitted
- **THEN** its reservation remains held until its staged sheets are published or discarded
