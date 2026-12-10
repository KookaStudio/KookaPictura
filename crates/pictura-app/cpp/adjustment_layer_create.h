#pragma once

#include <QtCore/QString>

class QWidget;

namespace pictura {

class PictureView;

// Create an adjustment layer of `kind`. With `showNewLayerDialog` the New Layer
// dialog runs first, seeded with the kind's layer name, and its options shape
// the layer; Cancel creates nothing. Callers keep their own availability gates.
bool createAdjustmentLayer(PictureView& view, const QString& kind, QWidget* parent,
                           bool showNewLayerDialog);

} // namespace pictura
