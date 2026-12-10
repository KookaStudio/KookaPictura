#include "adjustment_layer_create.h"

#include "adjustment_catalogue.h"
#include "layer_new_dialog.h"

#include "api/layers_bridge.h"

namespace pictura {

bool createAdjustmentLayer(PictureView& view, const QString& kind, QWidget* parent,
                           bool showNewLayerDialog)
{
    if (!showNewLayerDialog) {
        return view.add_adjustment(kind);
    }
    QString defaultName;
    for (const AdjustmentKind& entry : adjustmentCatalogue()) {
        if (entry.kind == kind) {
            defaultName = entry.title;
            break;
        }
    }
    if (defaultName.isEmpty()) {
        return false;
    }
    LayerNewSpec spec;
    if (!LayerNewDialog::get(false, parent, &spec, defaultName, &view)) {
        return false;
    }
    // The mode-neutral fill has no meaning for an adjustment layer.
    return add_adjustment_layer(view, kind, spec.name, spec.color, spec.blend, spec.opacity,
                                spec.clipping);
}

} // namespace pictura
