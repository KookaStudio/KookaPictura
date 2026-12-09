# Design

## Context

The Paste As dialog (`menu_edit.cpp`) offers Smart Object, Pixels, Paths and
Shape Layer for `application/pdf` clipboard data. Smart Object and Pixels go
through the Ghostscript placement path. The owner chose to read the editable
outlines from the PDF itself, not from Illustrator's AICB clipboard data
(#1789).

## Decisions

**Curves come from PDF path operators.** A small content-stream interpreter in
`pictura-codec` (`pdf/import/artwork_paths.rs`) walks the first page. It
handles `q`/`Q`/`cm`, the construction operators `m l c v y re h`, and the
painting operators. A path ended by a painting operator (`S s f F f* B B* b
b*`) is kept. A path ended by `n` is discarded, because `W n` only sets a clip;
Illustrator and Qt both use `W n` for their artboard and page clips. `Do`
follows Form XObjects through their `/Matrix` up to a fixed depth, and images
are skipped. Text (`BT`…`ET`) is not converted. A stroked path pastes as its
centreline, which is the same geometry the AICB route would give.

This is approximate. CS6 builds these destinations from AICB, so subpath order,
anchor placement and handle values may differ from CS6. The result is marked
non-verified parity.

**Placement follows CS6's paste defaults.** One PDF point maps to
`ppi / 72` pixels, using the document's resolution (72 ppi when the document
has none), and y is flipped to the canvas's top-left origin. The bounds of the
outlines are centred on the canvas. They are not fitted, so artwork larger than
the canvas extends past it, as in CS6. Smart Object and Pixels keep their
existing 1 pt = 1 px placement, fitted to the canvas. That difference predates
this change.

**Destinations.** Paths replaces the Work Path and makes it the active path.
Shape Layer creates one shape layer above the target layer from every subpath,
filled with the foreground colour. It does not touch the Work Path. Each
destination records one "Paste" history state.

**Refusal.** A PDF that is unreadable, encrypted, or has no painted path keeps
Paths and Shape Layer disabled. A conversion that fails after the dialog closes
reports an error and changes nothing.

**Limits.** The interpreter reads at most 1 000 000 operators and 200 000 anchors
in total, and follows Form XObjects to a depth of 16. Past an anchor limit it
stops and refuses, so a hostile clipboard cannot exhaust memory.

## Risks

- PDFs from applications other than Illustrator may paint artwork as images or
  shading. Those yield no paths, so Paths and Shape Layer stay disabled.
