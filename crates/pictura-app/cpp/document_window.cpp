#include "document_window.h"

#include "image_view.h"

#include "api/document_bridge.h"
#include "api/layers_bridge.h"

#include <QtCore/QFileInfo>
#include <QtCore/QHash>

namespace pictura {

namespace {

// The label's mode name for an `image_mode()` key.
QString modeLabel(const QString& mode)
{
    static const QHash<QString, QString> labels = {
        {QStringLiteral("bitmap"), QStringLiteral("Bitmap")},
        {QStringLiteral("grayscale"), QStringLiteral("Grayscale")},
        {QStringLiteral("duotone"), QStringLiteral("Duotone")},
        {QStringLiteral("indexed"), QStringLiteral("Index")},
        {QStringLiteral("rgb"), QStringLiteral("RGB")},
        {QStringLiteral("cmyk"), QStringLiteral("CMYK")},
        {QStringLiteral("lab"), QStringLiteral("Lab")},
        {QStringLiteral("multichannel"), QStringLiteral("Multichannel")},
    };
    return labels.value(mode, mode.toUpper());
}

} // namespace

QString documentDisplayName(const DocEntry& doc)
{
    if (!doc.displayName.isEmpty()) {
        return doc.displayName;
    }
    if (!doc.path.isEmpty()) {
        return QFileInfo(doc.path).fileName();
    }
    return QStringLiteral("Untitled-%1").arg(doc.untitledNumber);
}

QString activeLayerName(const DocEntry& doc)
{
    if (!doc.view || doc.loading) {
        return {};
    }
    const QString path = layer_selection_anchor(*doc.view);
    const QString name = path.isEmpty() ? QString() : layer_name_for_path(*doc.view, path);
    return name;
}

QString fullLabel(const DocWindow* window)
{
    if (!window || !window->doc) {
        return QString();
    }
    const DocEntry& doc = *window->doc;
    QString label = documentDisplayName(doc);
    if (doc.loading) {
        return label;
    }
    const int ordinal = int(doc.windows.indexOf(const_cast<DocWindow*>(window))) + 1;
    if (ordinal >= 2) {
        label += QStringLiteral(":%1").arg(ordinal);
    }
    if (window->canvas) {
        label += QStringLiteral(" @ %1%").arg(qRound(window->canvas->zoom() * 100.0));
    }
    if (doc.view && doc.view->has_document()) {
        const QString mode = modeLabel(image_mode(*doc.view));
        const int bits = image_depth_bits(*doc.view);
        if (!mode.isEmpty() && bits > 0) {
            const QString layer = activeLayerName(doc);
            const QString prefix = layer.isEmpty() ? QString() : layer + QStringLiteral(", ");
            label += QStringLiteral(" (%1%2/%3)").arg(prefix, mode).arg(bits);
        }
    }
    if (doc.watermarkDetected) {
        label += QStringLiteral(" \u00A9");
    }
    return label;
}

} // namespace pictura
