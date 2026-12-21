#pragma once

#include <QtCore/QList>
#include <QtCore/QPair>
#include <QtCore/QString>
#include <QtCore/QtTypes>

namespace pictura {

class PictureView;

// The values a status readout needs beyond the document view itself.
struct StatusReadoutContext {
    PictureView* view = nullptr;
    QString currentTool;
    qint64 lastOperationMs = 0;
    int saveProgress = -1;
    int hdrExposure = 0;
};

// The governor and Efficiency figures the status bar and the Performance page
// read (#636), from `memory_status_json()`; -1 for a figure it cannot read.
struct MemoryReading {
    qint64 used = -1;
    qint64 ceiling = -1;
    qint64 computeMs = 0;
    qint64 ioMs = 0;
};

MemoryReading readMemory();

// CS6's Scratch Sizes form: `312.5M/2.04G`, an unknown side as `—`.
QString formatScratchSizes(qint64 used, qint64 available);

// Efficiency over the interval since the last reading in which time was
// measured: 100 % until something is, then the last value while idle.
class EfficiencyMeter {
public:
    int update(qint64 computeMs, qint64 ioMs);
    int percent() const { return percent_; }

private:
    qint64 compute_ = 0;
    qint64 io_ = 0;
    int percent_ = 100;
};

// The status bar's readout menu entries in CS6 order, as (key, label) pairs.
// Measurement Scale is Extended-only and omitted when not requested.
QList<QPair<QString, QString>> statusReadoutMenuEntries(bool includeMeasurementScale = true);

// The status bar's readout for `key` ("sizes", "profile", "dimensions",
// "measurementScale", "scratchSizes", "efficiency", "timing", "currentTool",
// "hdrExposure", "saveProgress", "smartObjects", "layerCount"). The document
// readouts show `—` without a document; the memory ones need none.
QString statusReadoutText(const QString& key, const StatusReadoutContext& context,
                          EfficiencyMeter& efficiency);
inline QString statusReadoutText(const QString& key, PictureView* view,
                                 EfficiencyMeter& efficiency)
{
    StatusReadoutContext context;
    context.view = view;
    return statusReadoutText(key, context, efficiency);
}

// CS6's document-sizes line, `Doc: <used>/<limit>`, or empty without a
// document. Shared by the Info panel and a floating window's status bar.
QString documentSizesText(PictureView* view);

// Whether `key` reads the governor and so goes stale without an event.
bool statusReadoutIsLive(const QString& key);

} // namespace pictura
