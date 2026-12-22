## ADDED Requirements

### Requirement: A live stroke does not force synchronous tile builds

While a paint stroke is active, tile requests SHALL follow the document's normal
synchronous/asynchronous rule. A document whose tiles are built asynchronously
MUST NOT switch to synchronous tile construction on the GUI thread merely because
a stroke is in progress. Small documents without forced async mode continue to
build tiles synchronously.

#### Scenario: A live stroke keeps asynchronous tile requests off the GUI thread [tp_paint_async]

- **WHEN** a document with forced asynchronous tile building starts a live paint
  stroke and requests missing tiles
- **THEN** the missing tiles are not built synchronously on the GUI thread while
  the stroke is active
