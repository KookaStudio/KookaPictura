## ADDED Requirements

### Requirement: Sub-region banded composites build bounded effect passes

A banded composite whose clip is a sub-region of the document SHALL build each
visible layer's effect pass bounded to that clip and MUST NOT build a
whole-document effect pass for that sub-region. A whole-document banded composite
MAY use the cached whole-layer effect pass. The resulting pixels MUST remain
byte-identical to compositing the same region on one canvas.

#### Scenario: A banded sub-region builds one bounded effect pass [bc_effect_region]

- **WHEN** a styled document is composited in bands over a sub-region that is
  smaller than the document
- **THEN** each styled layer builds one effect pass bounded to the sub-region,
  no whole-layer pass is built, and the result equals the single-canvas crop
