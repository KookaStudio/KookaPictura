# tools/type-edit-document-close Specification

## Purpose
Closing a document during a type edit commits the text first, and a tool commit made while the canvas is unbinding never re-enters the binding.

## Requirements

### Requirement: Closing a document commits its open type session first

When a document is closed while the Horizontal or Vertical Type tool (or a
Type Mask tool) has an open edit session on that document, the application
SHALL commit the session before it decides whether the document has unsaved
changes, so the unsaved-changes prompt covers the committed text. The close
SHALL NOT crash. Choosing Cancel SHALL keep the document open with the
committed text. Closing a document other than the one the session edits SHALL
leave the session open and uncommitted.

#### Scenario: Close the only document mid-edit [tedc_close_only]
- **WHEN** a single clean document is open, the Horizontal Type tool has typed text without committing it, and the document is closed
- **THEN** the application does not crash, the unsaved-changes prompt is raised once, and with Don't Save the document closes

#### Scenario: Cancel keeps the committed text [tedc_cancel]
- **WHEN** the same close is answered with Cancel
- **THEN** the document stays open, the session is closed, and the document holds a type layer with the typed text

#### Scenario: Closing another document leaves the session [tedc_other_document]
- **WHEN** two documents are open, the active one has an uncommitted type session, and the other document is closed
- **THEN** the session is still open on the active document and no type layer was added to it

### Requirement: Canvas binding is not re-entered during unbind

While the tool controller is unbinding its canvas, a request to bind a canvas
SHALL be ignored, so the active tool is deactivated once, its commit completes
with its services intact, and the canvas signals are connected at most once.

#### Scenario: Removing the document mid-edit [tedc_unbind_commits]
- **WHEN** the Horizontal Type tool has uncommitted text on the only document and the document is removed from the registry without the close path's commit, so unbinding its canvas commits the text and the commit refreshes the frame
- **THEN** the application does not crash, no document remains, and the tool controller is bound to no canvas

#### Scenario: Tab switch mid-edit [tedc_tab_switch]
- **WHEN** text is typed uncommitted on one of two documents and the other document's tab is made active
- **THEN** the first document gains one type layer and one history state, and a click and commit with the Type tool on the second document adds exactly one type layer there
