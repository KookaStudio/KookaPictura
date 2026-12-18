#pragma once

#include <QtCore/QString>
#include <QtCore/QVector>
#include <QtWidgets/QWidget>

#include <array>

class QLabel;

namespace pictura {

// The Histogram panel's statistics: Mean, Std Dev, Median, Pixels, Level,
// Count, Percentile, and Cache Level in two columns (#515).
class HistogramStatsBlock : public QWidget {
public:
    enum Field { Mean, StdDev, Median, Pixels, Level, Count, Percentile, CacheLevel, FieldCount };

    explicit HistogramStatsBlock(QWidget* parent = nullptr);

    // `stats` is `[mean, std_dev, median, pixels, count, percentile]`;
    // `first < 0` leaves Level, Count, and Percentile blank.
    void setStats(const QVector<double>& stats, int first, int last, int cacheLevel,
                  bool fractionalMedian);
    void clear();

    QString valueForTest(Field field) const;

private:
    std::array<QLabel*, FieldCount> values_{};
};

} // namespace pictura
