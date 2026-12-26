#include "adjustment_controls.h"

#include "color_picker_dialog.h"
#include "color_range_bar.h"
#include "photo_filter_dialog.h"
#include "ramp_slider.h"

#include <QtGui/QPixmap>
#include <QtWidgets/QCheckBox>
#include <QtWidgets/QComboBox>
#include <QtWidgets/QGridLayout>
#include <QtWidgets/QHBoxLayout>
#include <QtWidgets/QLabel>
#include <QtWidgets/QRadioButton>
#include <QtWidgets/QToolButton>
#include <QtWidgets/QVBoxLayout>

namespace pictura {
namespace {

QList<QColor> trackColors(const QString& title, const QString& key)
{
    const auto name = key.section(QLatin1Char('.'), -1);
    if (title == QLatin1String("Hue/Saturation")) {
        if (name.endsWith(QLatin1String("hue"), Qt::CaseInsensitive))
            return {Qt::red, Qt::yellow, Qt::green, Qt::cyan, Qt::blue, Qt::magenta, Qt::red};
        if (name.endsWith(QLatin1String("saturation"), Qt::CaseInsensitive))
            return {QColor(128, 128, 128), Qt::red};
        return {Qt::black, Qt::white};
    }
    if (title == QLatin1String("Color Balance")) {
        const QColor middle(128, 128, 128);
        if (name == QLatin1String("cyanRed")) return {Qt::cyan, middle, Qt::red};
        if (name == QLatin1String("magentaGreen")) return {Qt::magenta, middle, Qt::green};
        return {Qt::yellow, middle, Qt::blue};
    }
    if (title == QLatin1String("Channel Mixer") || title == QLatin1String("Black & White")) {
        if (name == QLatin1String("constant")) return {Qt::black, Qt::white};
        const auto color = QColor(name.endsWith(QLatin1Char('s')) ? name.chopped(1) : name);
        if (color.isValid()) return {Qt::black, color, Qt::white};
    }
    return {};
}

} // namespace

void AdjustmentControls::setPropertiesMode()
{
    properties_ = true;
    layout_->setSpacing(5);
}

void AdjustmentControls::arrangeProperties()
{
    for (const auto& row : rows_) {
        if (auto* slider = qobject_cast<RampSlider*>(row.control))
            slider->setRamp(trackColors(title_, row.key));
    }
    if (title_ == QLatin1String("Channel Mixer")) {
        if (auto* mono = controlForTest(QStringLiteral("monochrome"))) layout_->insertWidget(1, mono);
        mixerTotal_ = new QLabel(this);
        mixerTotal_->setObjectName(QStringLiteral("channelMixerTotal"));
        mixerTotal_->setAlignment(Qt::AlignRight);
        auto* line = new QWidget(this);
        auto* total = new QHBoxLayout(line);
        total->setContentsMargins(0, 0, 0, 0);
        total->addWidget(new QLabel(tr("Total:"), line));
        total->addWidget(mixerTotal_, 1);
        // Keep the summary immediately above the active channel's Constant.
        insert(line);
        for (const auto& row : rows_) {
            if (row.key.endsWith(QLatin1String(".constant"))) insert(row.widget);
        }
    } else if (title_ == QLatin1String("Black & White")) {
        if (auto* tint = controlForTest(QStringLiteral("tint"))) {
            layout_->insertWidget(0, tint);
            if (auto* color = controlForTest(QStringLiteral("tintColor"))) {
                auto* swatch = color->parentWidget();
                layout_->insertWidget(1, swatch);
                connect(static_cast<QCheckBox*>(tint), &QCheckBox::toggled, swatch, &QWidget::setEnabled);
            }
        }
    } else if (title_ == QLatin1String("Hue/Saturation")) {
        if (auto* colorize = controlForTest(QStringLiteral("colorize"))) insert(colorize);
        spectrum_ = new ColorRangeBar(this);
        spectrum_->setFixedHeight(30);
        spectrum_->setAccessibleName(tr("Original and adjusted hue"));
        insert(spectrum_);
    } else if (title_ == QLatin1String("Selective Color") && groups_) {
        const QList<QColor> colors{Qt::red, Qt::yellow, Qt::green, Qt::cyan, Qt::blue, Qt::magenta,
                                   Qt::white, Qt::gray, Qt::black};
        for (int i = 0; i < groups_->count() && i < colors.size(); ++i) {
            QPixmap chip(12, 12);
            chip.fill(colors.at(i));
            groups_->setItemIcon(i, QIcon(chip));
        }
    }
}

void AdjustmentControls::refreshReadouts()
{
    if (spectrum_) {
        for (const auto& row : rows_) {
            if (row.widget->isHidden() || !row.key.endsWith(QLatin1String("hue"), Qt::CaseInsensitive))
                continue;
            if (auto* slider = qobject_cast<QSlider*>(row.control)) spectrum_->setHueShift(slider->value());
        }
    }
    if (properties_ && title_ == QLatin1String("Black & White")) {
        auto* tint = qobject_cast<QCheckBox*>(controlForTest(QStringLiteral("tint")));
        auto* swatch = controlForTest(QStringLiteral("tintColor"));
        if (tint && swatch) swatch->parentWidget()->setEnabled(tint->isChecked());
    }
    if (!mixerTotal_ || !groups_) return;
    int total = 0;
    for (const auto& row : rows_) {
        if (row.group == groups_->currentIndex() && !row.key.endsWith(QLatin1String(".constant"))) {
            if (auto* slider = qobject_cast<QSlider*>(row.control)) total += slider->value();
        }
    }
    mixerTotal_->setText(QStringLiteral("%1%2 %").arg(total > 0 ? QStringLiteral("+") : QString()).arg(total));
}

void AdjustmentControls::addPhotoFilter(const QStringList& cells)
{
    auto* holder = new QWidget(this);
    auto* grid = new QGridLayout(holder);
    grid->setContentsMargins(0, 0, 0, 0);
    auto* named = new QRadioButton(tr("Filter:"), holder);
    auto* custom = new QRadioButton(tr("Color:"), holder);
    auto* filter = new QComboBox(holder);
    filter->setAccessibleName(tr("Photo Filter"));
    filter->setObjectName(QStringLiteral("propertiesPhotoFilter"));
    filter->setSizeAdjustPolicy(QComboBox::AdjustToMinimumContentsLengthWithIcon);
    populatePhotoFilters(filter);
    auto* color = new QToolButton(holder);
    color->setAccessibleName(tr("Filter color"));
    color->setObjectName(QStringLiteral("adjustmentColor.color"));
    color->setIconSize(QSize(26, 26));
    grid->addWidget(named, 0, 0);
    grid->addWidget(filter, 0, 1);
    grid->addWidget(custom, 1, 0);
    grid->addWidget(color, 1, 1, Qt::AlignLeft);
    grid->setColumnStretch(1, 1);
    const auto load = [filter, named, custom, color](double v) {
        const auto rgb = uint(v);
        QPixmap chip(color->iconSize());
        chip.fill(QColor::fromRgb(rgb));
        color->setIcon(QIcon(chip));
        color->setProperty("rgb", rgb);
        const int index = filter->findData(rgb);
        if (index >= 0) filter->setCurrentIndex(index);
        (index >= 0 ? named : custom)->setChecked(true);
    };
    const auto apply = [this, load](uint rgb) {
        load(rgb);
        emit valueChanged(QStringLiteral("color"), rgb);
        emit gestureEnded();
    };
    const auto select = [apply, filter] { apply(filter->currentData().toUInt()); };
    connect(filter, &QComboBox::activated, holder, select);
    connect(named, &QRadioButton::clicked, holder, select);
    const auto pick = [this, color, load, apply] {
        const auto previous = color->property("rgb").toUInt();
        const auto next = ColorPickerDialog::getColor(QColor::fromRgb(previous), this, tr("Photo Filter Color"));
        if (next.isValid()) apply(next.rgb() & 0xffffffu);
        else load(previous);
    };
    connect(custom, &QRadioButton::clicked, holder, pick);
    connect(color, &QToolButton::clicked, holder, pick);
    load(cells.value(4).toDouble());
    insert(holder);
    rows_.push_back({cells.value(1), -1, holder, color, load});
}

} // namespace pictura
