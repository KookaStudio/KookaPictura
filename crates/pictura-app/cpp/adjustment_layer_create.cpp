#include "adjustment_layer_create.h"

#include "adjustment_catalogue.h"
#include "layer_new_dialog.h"

#include "api/layers_bridge.h"

#include <QtCore/QPointer>
#include <QtWidgets/QWidget>

namespace pictura {

namespace {

// The main window that owns `widget`, past any floating panel or document
// window: the dialog then blocks the document tabs and menus.
QWidget* ownerWindow(QWidget* widget)
{
    QWidget* window = widget ? widget->window() : nullptr;
    while (window && window->parentWidget()) {
        window = window->parentWidget()->window();
    }
    return window;
}

} // namespace

bool createAdjustmentLayer(const QString& kind, QWidget* parent, bool showNewLayerDialog,
                           const std::function<PictureView*()>& activeView,
                           AdjustmentLayerCreation* created)
{
    if (created) {
        *created = AdjustmentLayerCreation{};
    }
    PictureView* initial = activeView ? activeView() : nullptr;
    if (!initial) {
        return false;
    }
    if (!showNewLayerDialog) {
        if (!initial->add_adjustment(kind)) {
            return false;
        }
        if (created) {
            *created = AdjustmentLayerCreation{kind, QString(), 0, QStringLiteral("norm"), 255,
                                               false};
        }
        return true;
    }
    QString title;
    for (const AdjustmentKind& entry : adjustmentCatalogue()) {
        if (entry.kind == kind) {
            title = entry.title;
            break;
        }
    }
    if (title.isEmpty()) {
        return false;
    }
    // CS6 numbers the suggestion: the first Curves layer is offered as `Curves 1`.
    const QString defaultName = initial->next_layer_name(title);
    QPointer<PictureView> target(initial);
    LayerNewSpec spec;
    if (!LayerNewDialog::getContentLayer(ownerWindow(parent), &spec, defaultName, initial)) {
        return false;
    }
    // Floating document windows stay usable under the dialog, so the document
    // may have closed or another one become active meanwhile.
    if (!target || activeView() != target.data()) {
        return false;
    }
    if (!add_adjustment_layer(*target, kind, spec.name, spec.color, spec.blend, spec.opacity,
                              spec.clipping, ::rust::Slice<const std::uint8_t>{nullptr, 0})) {
        return false;
    }
    if (created) {
        *created = AdjustmentLayerCreation{kind, spec.name, spec.color, spec.blend, spec.opacity,
                                           spec.clipping};
    }
    return true;
}

} // namespace pictura
