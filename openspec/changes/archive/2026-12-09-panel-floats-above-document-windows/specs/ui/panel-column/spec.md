# Spec Delta

## ADDED Requirements

### Requirement: Floating panels stay above document windows

A floating panel overlay SHALL stay above the application's floating document
windows. Raising or activating a floating document window SHALL raise the
overlays above it, so a panel the user has torn off is not hidden by a document
float.

#### Scenario: A floating panel stays above a document float [fp_float_above_documents]

- **WHEN** the Tools column floats and a document window is floated and
  activated
- **THEN** the floating Tools overlay is raised above the floating document
  window
