#include "slider_dialog.h"

#include "adjustment_presets.h"

#include <QtWidgets/QCheckBox>
#include <QtWidgets/QGridLayout>
#include <QtWidgets/QHBoxLayout>
#include <QtWidgets/QPushButton>
#include <QtWidgets/QSpinBox>
#include <QtWidgets/QVBoxLayout>

#include <algorithm>
#include <cmath>

namespace pictura {

SliderDialog::SliderDialog(PictureView* view, const QByteArray& block, const QRect& visible,
                           const QString& title, const QVector<Row>& rows,
                           const QStringList& extraButtons, QWidget* parent)
    : AdjustmentDialog(view, block, visible, title, parent)
{
    auto* outer = new QHBoxLayout(this);
    outer->setContentsMargins(12, 12, 12, 12);
    outer->setSpacing(16);

    auto* left = new QVBoxLayout;
    addPresetRow(left);
    rows_ = rows;
    auto* grid = new QGridLayout;
    grid->setColumnStretch(1, 1);
    grid->setVerticalSpacing(6);
    for (int i = 0; i < rows.size(); ++i) {
        addStackedRow(grid, i * 3, rows[i].label, rows[i].key);
        grid->setRowMinimumHeight(i * 3 + 2, 8);
    }
    left->addLayout(grid);
    left->addStretch(1);
    // Photoshop's bottom row: Use Legacy at the left (Brightness/Contrast
    // only), Preview at the right.
    auto* bottom = new QHBoxLayout;
    if (param(QStringLiteral("useLegacy"), -1.0) >= 0.0) {
        legacy_ = new QCheckBox(tr("Use Legacy"), this);
        legacy_->setObjectName(QStringLiteral("useLegacy"));
        legacy_->setChecked(param(QStringLiteral("useLegacy")) != 0.0);
        connect(legacy_, &QCheckBox::toggled, this, [this](bool on) {
            if (setParam(QStringLiteral("useLegacy"), on ? 1.0 : 0.0)) {
                reloadFromBlock();
            }
        });
        bottom->addWidget(legacy_);
    }
    bottom->addStretch(1);
    bottom->addWidget(previewCheck());
    left->addLayout(bottom);
    outer->addLayout(left, 1);

    QVBoxLayout* buttons = buttonColumn(extraButtons);
    buttons->addStretch(1);
    outer->addLayout(buttons);

    setMinimumWidth(420);
}

void SliderDialog::applyAuto()
{
    if (adjustmentPresetKind(block()) == QLatin1String("vibrance")) {
        const QString key = QStringLiteral("vibrance");
        const int amount = vibranceAutoAmount();
        if (amount > 0 && amount != param(key) && setParam(key, amount)) {
            reloadFromBlock();
        }
        return;
    }
    bool brightnessRow = false;
    bool contrastRow = false;
    for (const Row& row : rows_) {
        brightnessRow = brightnessRow || row.key == QLatin1String("brightness");
        contrastRow = contrastRow || row.key == QLatin1String("contrast");
    }
    int lo = 0;
    int hi = 0;
    if (!brightnessRow || !contrastRow || !autoEndpoints(0, lo, hi)) {
        return;
    }
    // Behavioral approximation of Photoshop's closed fit: brightness centres
    // the occupied range, then contrast stretches it to fill 0..255.
    double brightness = 0.0;
    double contrast = 0.0;
    if (param(QStringLiteral("useLegacy")) != 0.0) {
        // Legacy shifts, then stretches about 128 by 100 / (100 − c).
        // ponytail: the dialog really pivots at the image's rounded mean luma,
        // not 128, so this fit drifts on images far from mid-grey.
        brightness = std::clamp(128.0 - (lo + hi) / 2.0, -100.0, 100.0);
        const double stretch = 127.5 / std::max((hi - lo) / 2.0, 1.0);
        contrast = stretch >= 1.0 ? 100.0 - 100.0 / stretch : 100.0 * (stretch - 1.0);
        contrast = std::clamp(contrast, -100.0, 99.0);
    } else {
        // The normal curve starts as a line of slope 2^(b/110), which carries
        // the midpoint to 0.5; the contrast sine's mid slope is
        // 1 + 2π·0.00098·c. Above mid-grey the lowered curve is not a line,
        // so this undershoots there.
        const double mid = std::max((lo + hi) / 510.0, 1e-3);
        brightness = std::clamp(110.0 * std::log2(0.5 / mid), -150.0, 150.0);
        const double half = std::pow(2.0, brightness / 110.0) * (hi - lo) / 510.0;
        const double slope = half > 0.0 ? 0.5 / half : 1.0;
        contrast = std::clamp((slope - 1.0) / (2.0 * M_PI * 0.00098), -50.0, 100.0);
    }
    if (!setParams({{QStringLiteral("brightness"), std::round(brightness)},
                    {QStringLiteral("contrast"), std::round(contrast)}})) {
        return;
    }
    reloadFromBlock();
}

void SliderDialog::reloadFromBlock()
{
    for (const Row& row : rows_) {
        auto* spin = findChild<QSpinBox*>(row.key);
        auto* slider = findChild<QSlider*>(row.key + QStringLiteral("Slider"));
        if (!spin || !slider) {
            continue;
        }
        const QSignalBlocker blockSpin(spin);
        const QSignalBlocker blockSlider(slider);
        // Use Legacy changes Brightness/Contrast's ranges.
        if (const ParamSpec range = spec(paramKey(row.key)); range.valid) {
            spin->setRange(qRound(range.min), qRound(range.max));
            slider->setRange(qRound(range.min), qRound(range.max));
        }
        spin->setValue(qRound(param(row.key)));
        slider->setValue(spin->value());
    }
    if (legacy_) {
        const QSignalBlocker block(legacy_);
        legacy_->setChecked(param(QStringLiteral("useLegacy")) != 0.0);
    }
}

QWidget* SliderDialog::controlForTest(const QString& key) const
{
    return findChild<QSpinBox*>(key);
}

} // namespace pictura

#include "moc_slider_dialog.cpp"
