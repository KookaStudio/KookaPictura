#include "status_readouts.h"

#include <QtCore/QCoreApplication>
#include <QtCore/QJsonDocument>
#include <QtCore/QJsonObject>

#include <algorithm>
#include <cmath>

#include "api/document_bridge.h"
#include "api/engine_bridge.h"
#include "api/layers_api.h"
#include "api/paint_bridge.h"
#include "localization.h"

namespace pictura {

namespace {

QString formatPpi(double ppi)
{
    if (!std::isfinite(ppi) || ppi <= 0.0) {
        ppi = 72.0;
    }
    const QLocale locale = uiNumericLocale();
    if (std::abs(ppi - std::round(ppi)) < 1e-6) {
        return locale.toString(qRound64(ppi));
    }
    QString text = locale.toString(ppi, 'f', 2);
    while (text.endsWith(QLatin1Char('0'))) {
        text.chop(1);
    }
    if (text.endsWith(locale.decimalPoint())) {
        text.chop(1);
    }
    return text;
}

QString formatTiming(qint64 milliseconds)
{
    if (milliseconds < 1000) {
        return QStringLiteral("%1 ms").arg(qMax<qint64>(0, milliseconds));
    }
    return QStringLiteral("%1 s").arg(uiNumericLocale().toString(double(milliseconds) / 1000.0, 'f', 2));
}

QString smartObjectsText(PictureView* view)
{
    int missing = 0;
    int changed = 0;
    if (view && view->has_document()) {
        for (const layers_api::LayerRow& row : layers_api::rows(*view)) {
            if (!row.smartObject) {
                continue;
            }
            // Embedded smart objects carry their source; only a placed source
            // with no resolved object is missing, and linked changes are not
            // tracked by the engine yet.
            if (row.placed && row.kind.isEmpty()) {
                ++missing;
            }
        }
    }
    return QCoreApplication::translate("StatusReadouts", "Missing: %1 Changed: %2")
        .arg(missing)
        .arg(changed);
}

QString layerCountText(PictureView* view)
{
    if (!view || !view->has_document()) {
        return QStringLiteral("—");
    }
    int layers = 0;
    int groups = 0;
    for (const layers_api::LayerRow& row : layers_api::rows(*view)) {
        if (row.kind == QStringLiteral("group")) {
            ++groups;
        } else {
            ++layers;
        }
    }
    const auto countLabel = [](int count, const QString& singular, const QString& plural) {
        return count == 1 ? QStringLiteral("1 %1").arg(singular)
                          : QStringLiteral("%1 %2").arg(count).arg(plural);
    };
    QString text = countLabel(layers, QStringLiteral("Layer"), QStringLiteral("Layers"));
    if (groups > 0) {
        text += QStringLiteral(", ")
                + countLabel(groups, QStringLiteral("Group"), QStringLiteral("Groups"));
    }
    return text;
}

} // namespace

MemoryReading readMemory()
{
    const QJsonObject json = QJsonDocument::fromJson(memory_status_json().toUtf8()).object();
    const auto bytes = [](const QJsonValue& value) {
        return value.isDouble() ? qint64(value.toDouble()) : qint64(-1);
    };
    const QJsonObject efficiency = json.value(QStringLiteral("efficiency")).toObject();
    MemoryReading reading;
    reading.used = bytes(json.value(QStringLiteral("used")));
    reading.ceiling = bytes(json.value(QStringLiteral("ceiling")));
    reading.computeMs = qint64(efficiency.value(QStringLiteral("compute_ms")).toDouble());
    reading.ioMs = qint64(efficiency.value(QStringLiteral("io_ms")).toDouble());
    return reading;
}

QString formatScratchSizes(qint64 used, qint64 available)
{
    const auto side = [](qint64 bytes) {
        constexpr double kMiB = 1024.0 * 1024.0;
        constexpr double kGiB = kMiB * 1024.0;
        if (bytes < 0) {
            return QStringLiteral("—");
        }
        if (bytes >= qint64(kGiB)) {
            return QString::number(double(bytes) / kGiB, 'f', 2) + QLatin1Char('G');
        }
        return QString::number(double(bytes) / kMiB, 'f', 1) + QLatin1Char('M');
    };
    return side(used) + QLatin1Char('/') + side(available);
}

int EfficiencyMeter::update(qint64 computeMs, qint64 ioMs)
{
    const qint64 compute = std::max<qint64>(0, computeMs - compute_);
    const qint64 io = std::max<qint64>(0, ioMs - io_);
    if (compute + io > 0) {
        percent_ = int(compute * 100 / (compute + io));
        compute_ = computeMs;
        io_ = ioMs;
    }
    return percent_;
}

QList<QPair<QString, QString>> statusReadoutMenuEntries(bool includeMeasurementScale)
{
    const auto tr = [](const char* text) {
        return QCoreApplication::translate("PicturaMainWindow", text);
    };
    QList<QPair<QString, QString>> entries = {
        {QStringLiteral("sizes"), tr("Document Sizes")},
        {QStringLiteral("profile"), tr("Document Profile")},
        {QStringLiteral("dimensions"), tr("Document Dimensions")},
    };
    if (includeMeasurementScale) {
        entries.append(qMakePair(QStringLiteral("measurementScale"), tr("Measurement Scale")));
    }
    const QPair<QString, QString> rest[] = {
        {QStringLiteral("scratchSizes"), tr("Scratch Sizes")},
        {QStringLiteral("efficiency"), tr("Efficiency")},
        {QStringLiteral("timing"), tr("Timing")},
        {QStringLiteral("currentTool"), tr("Current Tool")},
        {QStringLiteral("hdrExposure"), tr("32-bit Exposure")},
        {QStringLiteral("saveProgress"), tr("Save Progress")},
        {QStringLiteral("smartObjects"), tr("Smart Objects")},
        {QStringLiteral("layerCount"), tr("Layer Count")},
    };
    for (const auto& entry : rest) {
        entries.append(entry);
    }
    return entries;
}

QString statusReadoutText(const QString& key, const StatusReadoutContext& context,
                          EfficiencyMeter& efficiency)
{
    PictureView* view = context.view;
    if (key == QStringLiteral("scratchSizes")) {
        const MemoryReading reading = readMemory();
        return formatScratchSizes(reading.used, reading.ceiling);
    }
    if (key == QStringLiteral("efficiency")) {
        const MemoryReading reading = readMemory();
        return QStringLiteral("%1%").arg(efficiency.update(reading.computeMs, reading.ioMs));
    }
    if (key == QStringLiteral("timing")) {
        return formatTiming(context.lastOperationMs);
    }
    if (key == QStringLiteral("currentTool")) {
        return context.currentTool.isEmpty() ? QStringLiteral("—") : context.currentTool;
    }
    if (key == QStringLiteral("saveProgress")) {
        return context.saveProgress >= 0
                   ? QStringLiteral("Saving %1%").arg(context.saveProgress)
                   : QStringLiteral("—");
    }
    if (key == QStringLiteral("smartObjects")) {
        return smartObjectsText(view);
    }
    if (!view || !view->has_document()) {
        return QStringLiteral("—");
    }
    const int width = view->document_width();
    const int height = view->document_height();
    if (key == QStringLiteral("sizes")) {
        return documentSizesText(view);
    }
    if (key == QStringLiteral("profile")) {
        return document_profile_name(*view);
    }
    if (key == QStringLiteral("measurementScale")) {
        return measurement_scale_text(*view);
    }
    if (key == QStringLiteral("hdrExposure")) {
        if (hdr_preview_options(*view).empty()) {
            return QStringLiteral("Exposure works in 32-bit only");
        }
        return QStringLiteral("%1 EV").arg(double(context.hdrExposure) / 16.0, 0, 'f', 2);
    }
    if (key == QStringLiteral("layerCount")) {
        return layerCountText(view);
    }
    return QStringLiteral("%1 px x %2 px (%3 ppi)")
        .arg(width)
        .arg(height)
        .arg(formatPpi(document_ppi(*view)));
}

bool statusReadoutIsLive(const QString& key)
{
    return key == QStringLiteral("scratchSizes") || key == QStringLiteral("efficiency")
           || key == QStringLiteral("timing") || key == QStringLiteral("currentTool")
           || key == QStringLiteral("saveProgress") || key == QStringLiteral("hdrExposure");
}

QString documentSizesText(PictureView* view)
{
    if (!view || !view->has_document()) {
        return QString();
    }
    const ::rust::Vec<double> bytes = document_size_bytes(*view);
    if (bytes.size() != 2) {
        return QString();
    }
    const auto format = [](double value) {
        constexpr double kMiB = 1024.0 * 1024.0;
        if (value >= kMiB) {
            return uiNumericLocale().toString(value / kMiB, 'f', 1) + QLatin1Char('M');
        }
        return uiNumericLocale().toString(value / 1024.0, 'f', 1) + QLatin1Char('K');
    };
    return QCoreApplication::translate("InfoPanel", "Doc: %1/%2")
        .arg(isolateUiNumber(format(bytes[0])), isolateUiNumber(format(bytes[1])));
}

} // namespace pictura
