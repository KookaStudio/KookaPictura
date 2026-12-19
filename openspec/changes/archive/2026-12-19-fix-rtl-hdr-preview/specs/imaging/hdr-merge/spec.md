## ADDED Requirements

### Requirement: Render HDR previews without blocking interaction

The HDR preview SHALL keep zoom geometry and edit controls responsive while rendering a requested preview. It SHALL retain the previous displayed image until the latest requested preview is ready. Superseded requests SHALL NOT replace the displayed preview or its histogram. A preview job SHALL NOT require the dialog to remain open.

#### Scenario: Render the latest preview after rapid edits [hdr_preview_latest]

- **WHEN** the current preview render is pending and the user changes tone controls or zoom again
- **THEN** the dialog SHALL respond immediately and display the latest requested settings and zoom after rendering

#### Scenario: Close an HDR preview with a pending render [hdr_preview_close]

- **WHEN** the preview dialog is cancelled before a pending preview finishes
- **THEN** closing SHALL release the dialog immediately and the late result SHALL leave the document state untouched

#### Scenario: Keep the HDR zoom anchor in an RTL interface [hdr_preview_rtl_zoom]

- **WHEN** the pointer is over a scrollable HDR preview in a right-to-left interface and the user zooms
- **THEN** the same document point SHALL stay under the pointer where the scroll range permits
