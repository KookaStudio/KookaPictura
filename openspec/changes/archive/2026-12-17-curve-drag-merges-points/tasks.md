## 1. Test sources

- [x] 1.1 Add `tst_shared_widgets` cases for drag merging with and without the Curves controls, passing a point without overlap, endpoint survival and the numeric clamp.

## 2. Implementation

- [x] 2.1 Add `CurveWidget::absorbUnder` and call it from both drag paths in `mouseMoveEvent`.

## 3. Follow-up

- [x] 3.1 Compile and run the affected tests and repository gates.
- [x] 3.2 Review ROADMAP and PARITY, then archive this change.
