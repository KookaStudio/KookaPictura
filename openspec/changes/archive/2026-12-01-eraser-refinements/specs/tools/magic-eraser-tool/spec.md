# Spec Delta

## ADDED Requirements

### Requirement: Atomic Magic Eraser Background conversion

A successful Magic Eraser click on a Background SHALL convert it to a normal layer and erase to transparency as one undoable history state. Undo SHALL restore the Background and its pixels; redo SHALL restore the converted and erased layer. A no-op or cancelled operation SHALL leave the Background and history unchanged, whether performed synchronously or as a document job. Transparency-locked ordinary layers SHALL continue to use background-colour fill.

#### Scenario: Convert and undo [magic_background]
- **WHEN** Magic Eraser erases an opaque Background through either synchronous or document-job execution
- **THEN** one state contains both conversion and transparent pixels, undo restores the original Background and redo restores the result

#### Scenario: No-op and cancelled jobs [magic_noop]
- **WHEN** a zero-effect click or cancelled document job targets a Background
- **THEN** its identity, pixels and history remain unchanged

#### Scenario: Ordinary transparency lock [magic_locked]
- **WHEN** Magic Eraser erases a transparency-locked ordinary layer
- **THEN** the affected pixels receive the background colour and retain alpha
