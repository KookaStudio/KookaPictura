#include "histogram_stats_block.h"

#include "localization.h"

#include <QtCore/QCoreApplication>
#include <QtCore/QLocale>
#include <QtWidgets/QGridLayout>
#include <QtWidgets/QLabel>

namespace pictura {

HistogramStatsBlock::HistogramStatsBlock(QWidget* parent)
    : QWidget(parent)
{
    setObjectName(QStringLiteral("histogramStatistics"));
    auto* grid = new QGridLayout(this);
    grid->setContentsMargins(4, 2, 4, 2);
    grid->setHorizontalSpacing(8);
    grid->setVerticalSpacing(1);
    const char* labels[FieldCount] = {
        QT_TRANSLATE_NOOP("HistogramPanel", "Mean:"),
        QT_TRANSLATE_NOOP("HistogramPanel", "Std Dev:"),
        QT_TRANSLATE_NOOP("HistogramPanel", "Median:"),
        QT_TRANSLATE_NOOP("HistogramPanel", "Pixels:"),
        QT_TRANSLATE_NOOP("HistogramPanel", "Level:"),
        QT_TRANSLATE_NOOP("HistogramPanel", "Count:"),
        QT_TRANSLATE_NOOP("HistogramPanel", "Percentile:"),
        QT_TRANSLATE_NOOP("HistogramPanel", "Cache Level:"),
    };
    for (int field = 0; field < FieldCount; ++field) {
        // Mean…Pixels on the left, Level…Cache Level on the right, as CS6.
        const int row = field % 4;
        const int column = field < 4 ? 0 : 2;
        auto* label = new QLabel(QCoreApplication::translate("HistogramPanel", labels[field]), this);
        auto* value = new QLabel(this);
        value->setObjectName(QStringLiteral("histogramStat%1").arg(field));
        value->setMinimumWidth(48);
        grid->addWidget(label, row, column, Qt::AlignRight);
        grid->addWidget(value, row, column + 1, Qt::AlignLeft);
        values_[size_t(field)] = value;
    }
    grid->setColumnStretch(1, 1);
    grid->setColumnStretch(3, 1);
}

void HistogramStatsBlock::setStats(const QVector<double>& stats, int first, int last,
                                   int cacheLevel, bool fractionalMedian)
{
    if (stats.size() < 6) {
        clear();
        return;
    }
    const QLocale locale = uiNumericLocale();
    const auto decimal = [&](double value) { return locale.toString(value, 'f', 2); };
    const auto whole = [&](double value) { return locale.toString(qint64(value + 0.5)); };
    values_[Mean]->setText(decimal(stats[0]));
    values_[StdDev]->setText(decimal(stats[1]));
    values_[Median]->setText(fractionalMedian ? decimal(stats[2]) : whole(stats[2]));
    values_[Pixels]->setText(whole(stats[3]));
    if (first < 0) {
        values_[Level]->clear();
        values_[Count]->clear();
        values_[Percentile]->clear();
    } else {
        values_[Level]->setText(first == last
                                    ? locale.toString(first)
                                    : QStringLiteral("%1…%2").arg(locale.toString(first),
                                                                  locale.toString(last)));
        values_[Count]->setText(whole(stats[4]));
        values_[Percentile]->setText(decimal(stats[5]));
    }
    values_[CacheLevel]->setText(cacheLevel > 0 ? locale.toString(cacheLevel) : QString());
}

void HistogramStatsBlock::clear()
{
    for (QLabel* value : values_) {
        value->clear();
    }
}

QString HistogramStatsBlock::valueForTest(Field field) const
{
    return field >= 0 && field < FieldCount ? values_[size_t(field)]->text() : QString();
}

} // namespace pictura
