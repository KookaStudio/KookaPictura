# Spec Delta

## ADDED Requirements

### Requirement: Refine Edge large-document preview

The Refine Edge preview SHALL complete on a document larger than the preview
proxy without building a full-document composite. The preview SHALL be computed
from a reduced view-pyramid level whose longer side reaches the preview size,
and SHALL refine a proxy mask of the same size, so its working buffers are the
proxy's and not the document's. On OK the refinement SHALL be applied at
document size and SHALL record exactly one undo state.

#### Scenario: A large document previews at proxy size and applies [re_large_document]

- **WHEN** Refine Edge is opened on a document larger than the preview proxy with a positive Radius
- **THEN** the preview is non-empty at the proxy size (not the document size) and OK records exactly one undo state
