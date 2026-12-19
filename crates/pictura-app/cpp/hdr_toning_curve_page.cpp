#include "hdr_toning_curve_page.h"

#include "panels/curve_widget.h"

#include <QtCore/QCoreApplication>
#include <QtCore/QSignalBlocker>
#include <QtWidgets/QCheckBox>
#include <QtWidgets/QDoubleSpinBox>
#include <QtWidgets/QFormLayout>
#include <QtWidgets/QHBoxLayout>
#include <QtWidgets/QPushButton>
#include <QtWidgets/QVBoxLayout>

#include <algorithm>
#include <array>
#include <cmath>

namespace pictura {

namespace {

QString tr(const char* text)
{
    return QCoreApplication::translate("HdrToningCurvePage", text);
}

} // namespace

HdrToningCurvePage::HdrToningCurvePage(const QString& prefix, QWidget* parent)
    : QWidget(parent)
{
    auto* layout = new QVBoxLayout(this);
    curve_ = new CurveWidget(this);
    curve_->setObjectName(prefix + QStringLiteral("ToneCurve"));
    layout->addWidget(curve_);

    auto* fields = new QFormLayout;
    const auto makePercent = [this, fields](const QString& label, const QString& name) {
        auto* field = new QDoubleSpinBox(this);
        field->setObjectName(name);
        field->setRange(0.0, 100.0);
        field->setSingleStep(100.0 / 255.0);
        field->setSuffix(QStringLiteral(" %"));
        fields->addRow(label, field);
        return field;
    };
    input_ = makePercent(tr("Input"), prefix + QStringLiteral("CurveInput"));
    output_ = makePercent(tr("Output"), prefix + QStringLiteral("CurveOutput"));
    layout->addLayout(fields);

    auto* buttons = new QHBoxLayout;
    corner_ = new QCheckBox(tr("Corner"), this);
    corner_->setObjectName(prefix + QStringLiteral("CurveCorner"));
    corner_->setToolTip(tr("Make the curve angular at the selected point"));
    auto* reset = new QPushButton(tr("Reset"), this);
    reset->setObjectName(prefix + QStringLiteral("CurveReset"));
    buttons->addWidget(corner_);
    buttons->addStretch();
    buttons->addWidget(reset);
    layout->addLayout(buttons);

    const auto move = [this] {
        curve_->moveSelected(qRound(input_->value() * 2.55), qRound(output_->value() * 2.55));
    };
    connect(input_, &QDoubleSpinBox::editingFinished, this, move);
    connect(output_, &QDoubleSpinBox::editingFinished, this, move);
    connect(curve_, &CurveWidget::selectionChanged, this, &HdrToningCurvePage::showSelectedPoint);
    connect(curve_, &CurveWidget::curveChanged, this, [this] {
        showSelectedPoint();
        emit edited();
    });
    connect(corner_, &QCheckBox::toggled, curve_, &CurveWidget::setSelectedCorner);
    connect(reset, &QPushButton::clicked, this, [this] {
        HdrToningCurvePage::reset();
        emit resetClicked();
        emit edited();
    });
    showSelectedPoint();
}

void HdrToningCurvePage::setHistogram(const std::vector<double>& histogram)
{
    std::array<int, 256> bins{};
    int ticks = 0;
    if (histogram.size() == 2 + bins.size()) {
        for (size_t i = 0; i < bins.size(); ++i) {
            bins[i] = int(std::min(histogram[2 + i], 2147483647.0));
        }
        ticks = int(std::lround(histogram[1] - histogram[0]));
    }
    curve_->setBins(bins);
    curve_->setEvTicks(ticks);
}

std::vector<double> HdrToningCurvePage::samples() const
{
    const auto points = curve_->points();
    if (std::all_of(points.begin(), points.end(), [](QPointF p) { return p.x() == p.y(); })) {
        return {};
    }
    const auto& samples = curve_->normalizedSamples();
    return std::vector<double>(samples, samples + 256);
}

QVector<QPointF> HdrToningCurvePage::points() const
{
    return curve_->points();
}

QVector<bool> HdrToningCurvePage::corners() const
{
    return curve_->corners();
}

void HdrToningCurvePage::setCurve(const QVector<QPointF>& points, const QVector<bool>& corners)
{
    {
        const QSignalBlocker block(curve_);
        curve_->setPoints(points, corners);
    }
    showSelectedPoint();
}

void HdrToningCurvePage::reset()
{
    setCurve({QPointF(0.0, 0.0), QPointF(1.0, 1.0)}, {});
}

void HdrToningCurvePage::showSelectedPoint()
{
    const int index = curve_->selected();
    const auto points = curve_->points();
    const bool interior = index > 0 && index + 1 < points.size();
    input_->setEnabled(interior);
    output_->setEnabled(index >= 0);
    const QPointF point = index >= 0 && index < points.size() ? points.at(index) : QPointF{};
    const QSignalBlocker blockInput(input_);
    const QSignalBlocker blockOutput(output_);
    const QSignalBlocker blockCorner(corner_);
    input_->setValue(point.x() * 100.0);
    output_->setValue(point.y() * 100.0);
    corner_->setEnabled(interior);
    corner_->setChecked(curve_->isCorner(index));
}

} // namespace pictura

#include "moc_hdr_toning_curve_page.cpp"
