#pragma once

#include <QtCore/QMap>
#include <QtCore/QString>
#include <cstdint>

class QWidget;

namespace pictura {

constexpr int kMeasurementColumns = 18;
constexpr uint32_t kAllMeasurementPoints = (1u << kMeasurementColumns) - 1;

QString measurementColumnName(int column);

struct MeasurementPointSettings {
    uint32_t enabled = kAllMeasurementPoints;
    QMap<QString, uint32_t> presets;
    QString presetName;

    static MeasurementPointSettings load();
    bool save() const;
    bool edit(QWidget* parent);
};

} // namespace pictura
