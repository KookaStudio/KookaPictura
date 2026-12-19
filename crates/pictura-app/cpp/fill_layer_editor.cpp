#include "fill_layer_editor.h"

#include "color_picker_dialog.h"
#include "gradient_fill_dialog.h"
#include "layer_new_dialog.h"
#include "pattern_fill_dialog.h"

#include "api/layers_bridge.h"

#include <QtCore/QStringList>

namespace pictura {

namespace {

QString solidPayload(const QColor& color)
{
    return QString::number(color.rgb() & 0xffffff, 16).rightJustified(6, QLatin1Char('0'));
}

const char* kDefaultGradient = "linear|0|100|0|0:000000,4096:ffffff";

} // namespace

bool openFillLayerEditor(PictureView& view, const QString& path, QWidget* parent)
{
    const QString kind = layer_fill_kind(view, path);
    if (kind == QLatin1String("solid-color")) {
        const QColor color =
            ColorPickerDialog::getColor(QColor::fromRgba(layer_fill_color(view, path)), parent,
                                        QStringLiteral("Solid Color Fill"));
        return color.isValid() && set_layer_fill_color(view, path, color.rgba());
    }
    if (kind == QLatin1String("gradient")) {
        QString payload;
        if (!GradientFillDialog::getFill(layer_fill_gradient(view, path), parent, &payload)) {
            return false;
        }
        return set_layer_fill_gradient(view, path, payload);
    }
    if (kind == QLatin1String("pattern")) {
        QString payload;
        if (!PatternFillDialog::getFill(view, layer_fill_pattern(view, path), parent, &payload)) {
            return false;
        }
        return set_layer_fill_pattern(view, path, payload);
    }
    return false;
}

bool createFillLayerFromDialog(PictureView& view, const QString& kind, const QColor& solid,
                               QWidget* parent, bool showNewLayerDialog,
                               FillLayerCreation* createdOut)
{
    if (createdOut) {
        *createdOut = FillLayerCreation{};
    }
    if (kind != QLatin1String("solid-color") && kind != QLatin1String("gradient")
        && kind != QLatin1String("pattern")) {
        return false;
    }
    if (kind == QLatin1String("pattern") && !patterns_available(view)) {
        return false;
    }
    QString payload;
    QString name;
    int color = 0;
    QString blend = QStringLiteral("norm");
    int opacity = 255;
    if (showNewLayerDialog) {
        LayerNewSpec spec;
        const QString defaultName = kind == QLatin1String("solid-color") ? QStringLiteral("Color Fill 1")
                                    : kind == QLatin1String("gradient") ? QStringLiteral("Gradient Fill 1")
                                                                        : QStringLiteral("Pattern Fill 1");
        if (!LayerNewDialog::getContentLayer(parent, &spec, defaultName, &view)) {
            return false;
        }
        name = spec.name == defaultName ? QString() : spec.name;
        color = spec.color;
        blend = spec.blend;
        opacity = spec.opacity;
        if (kind == QLatin1String("solid-color")) {
            const QColor chosen =
                ColorPickerDialog::getColor(solid, parent, QStringLiteral("Solid Color Fill"));
            if (!chosen.isValid()) {
                return false;
            }
            payload = solidPayload(chosen);
        } else if (kind == QLatin1String("gradient")) {
            if (!GradientFillDialog::getFill(QString::fromLatin1(kDefaultGradient), parent,
                                             &payload)) {
                return false;
            }
        } else {
            if (!PatternFillDialog::getFill(view, QString(), parent, &payload)) {
                return false;
            }
        }
        const QString path = add_fill_layer(view, kind, payload, layer_selection_anchor(view),
                                            name, color, blend, opacity, spec.clipping);
        if (path.isEmpty()) {
            return false;
        }
        if (createdOut) {
            *createdOut = FillLayerCreation{kind, payload, name, color, blend, opacity,
                                            spec.clipping};
        }
        return true;
    }

    // Quick-add: create with the default content, then open the editor on it.
    if (kind == QLatin1String("solid-color")) {
        payload = solidPayload(solid);
    } else if (kind == QLatin1String("gradient")) {
        payload = QString::fromLatin1(kDefaultGradient);
    } else {
        PatternFillDialog initial(view, QString(), parent);
        payload = initial.payload();
        if (payload.isEmpty()) {
            return false;
        }
    }
    const QString created = add_fill_layer(view, kind, payload, layer_selection_anchor(view),
                                          QString(), 0, QStringLiteral("norm"), 255, false);
    if (created.isEmpty()) {
        return false;
    }
    openFillLayerEditor(view, created, parent);
    if (createdOut) {
        const QString actualKind = layer_fill_kind(view, created);
        QString actualPayload;
        if (actualKind == QLatin1String("solid-color")) {
            const quint32 argb = layer_fill_color(view, created);
            actualPayload = solidPayload(QColor::fromRgba(argb));
        } else if (actualKind == QLatin1String("gradient")) {
            actualPayload = layer_fill_gradient(view, created);
        } else if (actualKind == QLatin1String("pattern")) {
            actualPayload = layer_fill_pattern(view, created);
        }
        *createdOut = FillLayerCreation{actualKind.isEmpty() ? kind : actualKind, actualPayload,
                                        QString(), 0, QStringLiteral("norm"), 255, false};
    }
    return true;
}

} // namespace pictura
