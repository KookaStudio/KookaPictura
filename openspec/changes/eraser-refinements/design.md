# Design

## Context

The Background Eraser currently reduces alpha while preserving RGB. Its per-dab region, match strength, tip coverage and foreground protection already exist. The generic paint input accepts full tablet pose, but tablet events currently supply a constant wheel and eraser dabs omit pose. Pressure and wheel must reach this tool independently. Magic Eraser converts a Background in `erase_magic` before applying the mask; sync edits a clone and async runs the same operation as a document job.

## Goals / Non-Goals

**Goals:** Reduce sampled-colour fringes deterministically; use both documented controls for live size and tolerance; preserve transactional conversion and undo.

**Non-Goals:** Claim pixel parity with Photoshop's unpublished extraction, or change ordinary Eraser and other brush dynamics.

## Decisions

- Estimate background contribution at partially erased matched boundaries from the sampled colour and match/coverage, unmix straight RGB with bounded arithmetic, and leave fully transparent pixels safe. Restrict changes to eligible pixels within the active selection and brush; foreground protection wins. A `ponytail:` comment identifies the approximation. Merely reducing alpha leaves a visible coloured fringe; an Adobe-exact model has no available oracle.
- Store separate controls for size and tolerance, default Off. Scale the configured value by normalized selected pose input per dab, clamped to its legal range; Off and non-tablet input use the configured value. Qt exposes the airbrush thumbwheel as `QTabletEvent::tangentialPressure()`; check `QInputDevice::Capability::TangentialPressure` to distinguish a valid zero from unavailable input. Clamp supported negative values to zero, pass positive values through, and use neutral (1.0) only when unavailable. Forward this value from real tablet events through the existing pose path rather than manufacture wheel from pressure. Keep existing brush dynamics/overrides from applying the same control twice.
- Preserve the existing common Magic Eraser implementation and cloned/job transaction; add tests before changing it, fixing only a demonstrated failure. Conversion and pixel changes belong to one undo state. A no-op or cancelled job must not commit structural conversion.

## Risks / Trade-offs

- [Extraction can alter colours incorrectly when a pixel does not fit a foreground/background mixture] → bound the result, respect protection and selection, and test known mixtures and unchanged interiors; document the approximation without claiming parity.
- [Tablet devices differ in wheel availability] → missing pose uses neutral input, with mouse and full-pose synthetic tests.
- [Async cancellation or a zero-opacity click could leave a converted layer] → assert layer identity and history on both execution paths.
