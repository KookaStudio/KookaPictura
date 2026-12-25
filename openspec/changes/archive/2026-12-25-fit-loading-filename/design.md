# Design

## Context

The registry centers the card horizontally between vertical stretches. Its parent page can be wider than the card, whose width is limited to 280–380 pixels. A fixed vertical policy can constrain the card to a size hint calculated for a different text width.

## Goals / Non-Goals

Preserve the width limits, typography and progress controls. Leave line breaking, document decoding and cancellation semantics unchanged.

## Decisions

- Keep [QLabel word wrapping](https://doc.qt.io/qt-6/qlabel.html#wordWrap-prop). Use a flexible [size policy](https://doc.qt.io/qt-6/qsizepolicy.html#Policy-enum) so the card can grow or shrink with its contents. Reserving two lines would waste space for short names and fail for longer ones.
- Center the card on both axes in the whole page. Qt [applies horizontal alignment before computing height](https://codebrowser.dev/qt6/qtbase/src/widgets/kernel/qlayoutitem.cpp.html#439), and [QWidget delegates that calculation to its layout](https://doc.qt.io/qt-6/qwidget.html#heightForWidth). This accounts for the text, controls and margins without duplicating font calculations.

## Risks / Trade-offs

Font and theme changes can shift line breaks. Test the actual label height against the height requested for its rendered width and check control bounds during a delayed open.
