#pragma once

#include <QtCore/QString>

#include <functional>

class QWidget;

namespace pictura {

class PictureView;

struct AdjustmentLayerCreation {
    QString kind;
    QString name;
    int color = 0;
    QString blend = QStringLiteral("norm");
    int opacity = 255;
    bool clipping = false;
};

// Create an adjustment layer of `kind` in `activeView()`. With
// `showNewLayerDialog` the New Layer dialog runs first, seeded with the kind's
// layer name, and its options shape the layer; Cancel creates nothing, and so
// does a document that closed or stopped being active while the dialog was
// open. Callers keep their own availability gates.
bool createAdjustmentLayer(const QString& kind, QWidget* parent, bool showNewLayerDialog,
                           const std::function<PictureView*()>& activeView,
                           AdjustmentLayerCreation* created = nullptr);

} // namespace pictura
