# tools/magic-eraser-tool Specification

## Purpose
The Magic Eraser tool: erase a contiguous or global colour region in one
click.

## Requirements

### Requirement: Magic Eraser tool

A Magic Eraser click SHALL erase to transparency the pixels the Magic Wand
would select there — within Tolerance of the clicked colour, connected to it
when Contiguous, sampled from the active layer or with Sample All Layers from
the composite — at Opacity, with a softened edge when Anti-alias is on,
recording exactly one "Magic Eraser" history state when pixels changed. It
SHALL turn the Background into a layer first, SHALL fill a transparency-locked
layer with the background colour instead, and SHALL refuse a layer whose pixels
are locked.

#### Scenario: Erasing one of two regions

- **WHEN** the `magic_eraser_tool` self-test clicks one of two separate red squares on an opened white image
- **THEN** one "Magic Eraser" state is recorded, that square is transparent, and the other square and the white are kept

#### Scenario: Erasing every similar colour

- **WHEN** Contiguous is off and the white is clicked
- **THEN** all the white is transparent and the red square is kept

#### Scenario: Opacity scales the erase

- **WHEN** a masked pixel is erased at 50 % Opacity
- **THEN** half its alpha remains and its colour is unchanged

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
