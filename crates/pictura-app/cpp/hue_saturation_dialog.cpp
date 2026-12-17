#include "hue_saturation_dialog.h"
#include <QtCore/QCoreApplication>
#include <QtCore/QSignalBlocker>

#include "adjustment_presets.h"
#include "api/filters_bridge.h"
#include "icons.h"
#include "panels/color_range_bar.h"
#include "tools.h"

#include <QtGui/QColor>
#include <QtWidgets/QCheckBox>
#include <QtWidgets/QComboBox>
#include <QtWidgets/QGridLayout>
#include <QtWidgets/QHBoxLayout>
#include <QtWidgets/QLabel>
#include <QtWidgets/QSlider>
#include <QtWidgets/QSpinBox>
#include <QtWidgets/QToolButton>
#include <QtWidgets/QVBoxLayout>

#include <algorithm>
#include <cmath>

namespace pictura {

namespace {

const QStringList kRangePrefixes = {
    QString(),           QStringLiteral("reds."),  QStringLiteral("yellows."),
    QStringLiteral("greens."), QStringLiteral("cyans."), QStringLiteral("blues."),
    QStringLiteral("magentas."),
};
const QStringList kKeys = {QStringLiteral("hue"), QStringLiteral("saturation"),
                           QStringLiteral("lightness")};
const QString kCustom = QStringLiteral("Custom");
const int kDefaultBands[6][4] = {
    {315, 345, 15, 45},  {15, 45, 75, 105},   {75, 105, 135, 165},
    {135, 165, 195, 225}, {195, 225, 255, 285}, {255, 285, 315, 345},
};

::rust::Slice<const std::uint8_t> slice(const QByteArray& bytes)
{
    return {reinterpret_cast<const std::uint8_t*>(bytes.constData()),
            std::size_t(bytes.size())};
}

QByteArray bytes(const ::rust::Vec<std::uint8_t>& v)
{
    return QByteArray(reinterpret_cast<const char*>(v.data()), qsizetype(v.size()));
}

int wrap360(int v)
{
    return ((v % 360) + 360) % 360;
}

int rel360(int from, int to)
{
    return wrap360(to - from);
}

int signedDelta(int from, int to)
{
    int d = wrap360(to - from);
    if (d > 180) {
        d -= 360;
    }
    return d;
}

int circularDistance(int a, int b)
{
    const int d = qAbs(a - b) % 360;
    return qMin(d, 360 - d);
}

} // namespace

HueSaturationDialog::HueSaturationDialog(PictureView* view, const QByteArray& block,
                                         const QRect& visible, QWidget* parent)
    : AdjustmentDialog(view, block, visible, QStringLiteral("Hue/Saturation"), parent)
{
    auto* outer = new QHBoxLayout(this);
    outer->setContentsMargins(12, 12, 12, 12);
    outer->setSpacing(16);
    auto* left = new QVBoxLayout;
    left->setSpacing(6);

    auto* presetRow = new QHBoxLayout;
    presetRow->addWidget(new QLabel(QCoreApplication::translate("PicturaUi", "Preset:"), this));
    preset_ = new QComboBox(this);
    preset_->setObjectName(QStringLiteral("hueSaturationPreset"));
    preset_->addItem(QStringLiteral("Default"));
    preset_->insertSeparator(preset_->count());
    for (const BuiltinPreset& preset : builtinPresets(QStringLiteral("hue-saturation"))) {
        preset_->addItem(preset.name);
    }
    const QStringList saved = savedPresetNames(QStringLiteral("hue-saturation"));
    if (!saved.isEmpty()) {
        preset_->insertSeparator(preset_->count());
        preset_->addItems(saved);
    }
    preset_->insertSeparator(preset_->count());
    preset_->addItem(kCustom);
    presetRow->addWidget(preset_, 1);
    left->addLayout(presetRow);
    left->addSpacing(6);

    range_ = new QComboBox(this);
    range_->setObjectName(QStringLiteral("hueSaturationRange"));
    range_->addItems({QStringLiteral("Master"), QStringLiteral("Reds"), QStringLiteral("Yellows"),
                      QStringLiteral("Greens"), QStringLiteral("Cyans"), QStringLiteral("Blues"),
                      QStringLiteral("Magentas")});
    range_->setMinimumWidth(120);
    left->addWidget(range_, 0, Qt::AlignHCenter);

    auto* toolRow = new QHBoxLayout;
    const auto makePick = [&](const QString& name, const QString& tip) {
        auto* button = new QToolButton(this);
        button->setObjectName(name);
        button->setCheckable(true);
        button->setIcon(icon(QStringLiteral("tool.eyedropper")));
        button->setToolTip(tip);
        button->setAccessibleName(tip);
        toolRow->addWidget(button);
        return button;
    };
    eyedropper_ = makePick(QStringLiteral("hueSaturationEyedropper"),
                           QStringLiteral("Eyedropper"));
    addSample_ = makePick(QStringLiteral("hueSaturationAddSample"),
                          QStringLiteral("Add To Sample"));
    subtractSample_ = makePick(QStringLiteral("hueSaturationSubtractSample"),
                               QStringLiteral("Subtract From Sample"));
    onImage_ = new QToolButton(this);
    onImage_->setObjectName(QStringLiteral("hueSaturationOnImage"));
    onImage_->setCheckable(true);
    onImage_->setIcon(icon(QStringLiteral("curves.target")));
    onImage_->setText(QCoreApplication::translate("PicturaUi", "On-image"));
    onImage_->setToolButtonStyle(Qt::ToolButtonTextBesideIcon);
    onImage_->setToolTip(QStringLiteral("On-image adjustment tool"));
    onImage_->setAccessibleName(QStringLiteral("On-image adjustment tool"));
    toolRow->addWidget(onImage_);
    toolRow->addStretch(1);
    left->addLayout(toolRow);
    left->addSpacing(4);

    auto* grid = new QGridLayout;
    grid->setColumnStretch(1, 1);
    grid->setVerticalSpacing(4);
    addStackedRow(grid, 0, QStringLiteral("Hue:"), kKeys[0], 14);
    grid->setRowMinimumHeight(2, 6);
    addStackedRow(grid, 3, QStringLiteral("Saturation:"), kKeys[1], 14);
    grid->setRowMinimumHeight(5, 6);
    addStackedRow(grid, 6, QStringLiteral("Lightness:"), kKeys[2], 14);
    left->addLayout(grid);
    left->addSpacing(8);

    auto* checks = new QHBoxLayout;
    checks->addStretch(1);
    colorize_ = new QCheckBox(QCoreApplication::translate("PicturaUi", "Colorize"), this);
    colorize_->setObjectName(QStringLiteral("hueSaturationColorize"));
    checks->addWidget(colorize_);
    checks->addWidget(previewCheck());
    left->addLayout(checks);

    bar_ = new ColorRangeBar(this);
    bar_->setObjectName(QStringLiteral("hueSaturationRangeBar"));
    left->addWidget(bar_);
    left->addStretch(1);
    outer->addLayout(left, 1);

    QVBoxLayout* buttons = buttonColumn();
    buttons->addStretch(1);
    outer->addLayout(buttons);

    for (const QString& key : kKeys) {
        connect(findChild<QSpinBox*>(key), &QSpinBox::valueChanged, this, [this, key](int v) {
            if (key == kKeys[0] && bar_) {
                bar_->setHueShift(v);
            }
            if (!loading_) {
                markCustom();
            }
        });
    }
    connect(range_, &QComboBox::currentIndexChanged, this, &HueSaturationDialog::loadRange);
    connect(preset_, &QComboBox::activated, this, &HueSaturationDialog::applyPreset);
    connect(colorize_, &QCheckBox::toggled, this, [this](bool on) {
        if (!loading_) {
            setColorize(on);
        }
    });
    connect(bar_, &ColorRangeBar::bandChanged, this, &HueSaturationDialog::applyBand);
    connect(bar_, &ColorRangeBar::gestureStarted, this, [this] {
        if (!loading_) {
            markCustom();
        }
    });

    const auto armPick = [this](PickMode mode, QToolButton* button) {
        const bool on = button->isChecked();
        for (QToolButton* other : {eyedropper_, addSample_, subtractSample_}) {
            if (other != button) {
                QSignalBlocker block(other);
                other->setChecked(false);
            }
        }
        if (on) {
            QSignalBlocker block(onImage_);
            onImage_->setChecked(false);
        }
        armTool(CanvasTool::Pick, mode, on);
    };
    connect(eyedropper_, &QToolButton::clicked, this,
            [this, armPick] { armPick(PickMode::Eyedropper, eyedropper_); });
    connect(addSample_, &QToolButton::clicked, this,
            [this, armPick] { armPick(PickMode::Add, addSample_); });
    connect(subtractSample_, &QToolButton::clicked, this,
            [this, armPick] { armPick(PickMode::Subtract, subtractSample_); });
    connect(onImage_, &QToolButton::clicked, this, [this] {
        const bool on = onImage_->isChecked();
        if (on) {
            for (QToolButton* other : {eyedropper_, addSample_, subtractSample_}) {
                QSignalBlocker block(other);
                other->setChecked(false);
            }
        }
        armTool(CanvasTool::OnImage, PickMode::Eyedropper, on);
    });

    setMinimumWidth(520);
    loadRange();
}

HueSaturationDialog::~HueSaturationDialog()
{
    disarmCanvasTool();
}

void HueSaturationDialog::done(int result)
{
    disarmCanvasTool();
    AdjustmentDialog::done(result);
}

void HueSaturationDialog::setCanvasSampling(ToolController* tools)
{
    AdjustmentDialog::setCanvasSampling(tools);
    refreshCanvasBrush();
}

QString HueSaturationDialog::paramKey(const QString& key) const
{
    if (colorize_ && colorize_->isChecked() && range_ && range_->currentIndex() == 0) {
        if (key == kKeys[0]) {
            return QStringLiteral("colorizeHue");
        }
        if (key == kKeys[1]) {
            return QStringLiteral("colorizeSaturation");
        }
        if (key == kKeys[2]) {
            return QStringLiteral("colorizeLightness");
        }
    }
    return kRangePrefixes.value(range_ ? range_->currentIndex() : 0) + key;
}

void HueSaturationDialog::loadRange()
{
    loading_ = true;
    const bool colorize = param(QStringLiteral("colorize")) != 0.0;
    if (colorize_) {
        const QSignalBlocker block(colorize_);
        colorize_->setChecked(colorize);
    }
    if (range_) {
        const QSignalBlocker block(range_);
        if (colorize && range_->currentIndex() != 0) {
            range_->setCurrentIndex(0);
        }
    }
    for (const QString& key : kKeys) {
        syncParamRow(key);
    }
    loading_ = false;
    refreshRangeNames();
    refreshControlsForMode();
    loadBand();
}

void HueSaturationDialog::syncParamRow(const QString& key)
{
    auto* spin = findChild<QSpinBox*>(key);
    auto* slider = findChild<QSlider*>(key + QStringLiteral("Slider"));
    if (!spin) {
        return;
    }
    const ParamSpec range = spec(paramKey(key));
    const QSignalBlocker spinBlock(spin);
    if (slider) {
        const QSignalBlocker sliderBlock(slider);
        if (range.valid) {
            slider->setRange(qRound(range.min), qRound(range.max));
        }
        if (range.valid) {
            spin->setRange(qRound(range.min), qRound(range.max));
        }
        const int value = qRound(param(paramKey(key)));
        spin->setValue(value);
        slider->setValue(value);
        if (key == kKeys[0] && bar_) {
            bar_->setHueShift(value);
        }
    } else {
        if (range.valid) {
            spin->setRange(qRound(range.min), qRound(range.max));
        }
        const int value = qRound(param(paramKey(key)));
        spin->setValue(value);
        if (key == kKeys[0] && bar_) {
            bar_->setHueShift(value);
        }
    }
}

void HueSaturationDialog::reloadFromBlock() { loadRange(); }

QVector<int> HueSaturationDialog::bandForSlot(int slot) const
{
    if (slot < 0 || slot >= 6) {
        return {};
    }
    const QString text = image_adjustment_hue_band(slice(block()), slot);
    QVector<int> band;
    for (const QString& part : text.split(QLatin1Char(' '), Qt::SkipEmptyParts)) {
        bool ok = false;
        const int value = part.toInt(&ok);
        if (ok) {
            band.append(value);
        }
    }
    if (band.size() == 4) {
        return band;
    }
    return {kDefaultBands[slot][0], kDefaultBands[slot][1], kDefaultBands[slot][2],
            kDefaultBands[slot][3]};
}

void HueSaturationDialog::loadBand()
{
    if (!bar_) {
        return;
    }
    const bool colorize = colorize_ && colorize_->isChecked();
    if (colorize || !range_ || range_->currentIndex() == 0) {
        bar_->setBand({});
        bar_->setEditable(false);
        return;
    }
    bar_->setBand(bandForSlot(range_->currentIndex() - 1));
    bar_->setEditable(true);
}

void HueSaturationDialog::refreshRangeNames()
{
    if (!range_ || range_->count() < 7) {
        return;
    }
    static const char* kFamilies[6] = {"Reds", "Yellows", "Greens",
                                       "Cyans", "Blues", "Magentas"};
    int counts[6] = {0, 0, 0, 0, 0, 0};
    QStringList names;
    names << QStringLiteral("Master");
    for (int slot = 0; slot < 6; ++slot) {
        const QVector<int> band = bandForSlot(slot);
        const int span = rel360(band[1], band[2]);
        const int mid = wrap360(band[1] + span / 2);
        int best = 0;
        int bestDistance = 999;
        for (int family = 0; family < 6; ++family) {
            const int distance = circularDistance(mid, family * 60);
            if (distance < bestDistance) {
                bestDistance = distance;
                best = family;
            }
        }
        ++counts[best];
        QString name = QString::fromLatin1(kFamilies[best]);
        if (counts[best] > 1) {
            name += QStringLiteral(" %1").arg(counts[best]);
        }
        names << name;
    }
    const QSignalBlocker block(range_);
    for (int i = 1; i < 7; ++i) {
        range_->setItemText(i, names[i]);
    }
}

void HueSaturationDialog::refreshControlsForMode()
{
    const bool colorize = colorize_ && colorize_->isChecked();
    const bool rangeSelected = range_ && range_->currentIndex() > 0;
    if (range_) {
        range_->setEnabled(!colorize);
    }
    if (bar_) {
        bar_->setEditable(!colorize && rangeSelected);
    }
    for (QToolButton* button : {eyedropper_, addSample_, subtractSample_}) {
        if (button) {
            button->setEnabled(!colorize);
        }
    }
    if (colorize && activeTool_ == CanvasTool::Pick) {
        for (QToolButton* button : {eyedropper_, addSample_, subtractSample_}) {
            if (button) {
                const QSignalBlocker block(button);
                button->setChecked(false);
            }
        }
        activeTool_ = CanvasTool::None;
        disarmCanvasTool();
    }
}

void HueSaturationDialog::setColorize(bool on)
{
    if (loading_) {
        return;
    }
    QList<QPair<QString, double>> edits;
    if (on) {
        int hue = 0;
        if (tools()) {
            const QColor fg = tools()->foreground();
            if (fg.isValid() && fg.hsvSaturation() > 0 && fg.hsvHue() >= 0) {
                hue = fg.hsvHue();
            }
        }
        edits << qMakePair(QStringLiteral("colorize"), 1.0)
              << qMakePair(QStringLiteral("colorizeHue"), double(hue))
              << qMakePair(QStringLiteral("colorizeSaturation"), 25.0)
              << qMakePair(QStringLiteral("colorizeLightness"), 0.0);
    } else {
        edits << qMakePair(QStringLiteral("colorize"), 0.0);
    }
    if (range_) {
        const QSignalBlocker block(range_);
        range_->setCurrentIndex(0);
    }
    if (setParams(edits)) {
        markCustom();
    }
    loadRange();
}

bool HueSaturationDialog::editBand(int slot, const QVector<int>& band)
{
    if (band.size() != 4 || slot < 0 || slot >= 6) {
        return false;
    }
    const QByteArray next = bytes(image_adjustment_set_hue_band(
        slice(block()), slot, band[0], band[1], band[2], band[3]));
    if (next.isEmpty()) {
        return false;
    }
    const bool applied = setBlock(next);
    if (applied) {
        markCustom();
    }
    return applied;
}

void HueSaturationDialog::applyBand(const QVector<int>& band)
{
    if (loading_ || !range_ || range_->currentIndex() == 0) {
        return;
    }
    if (!editBand(range_->currentIndex() - 1, band)) {
        loadBand();
    }
}

void HueSaturationDialog::applyPreset(int index)
{
    const QString name = preset_->itemText(index);
    if (name == QLatin1String("Default")) {
        setBlock(defaultPresetBlock(QStringLiteral("hue-saturation")));
        return;
    }
    for (const BuiltinPreset& preset : builtinPresets(QStringLiteral("hue-saturation"))) {
        if (preset.name == name) {
            setBlock(preset.build(block()));
            return;
        }
    }
    if (savedPresetNames(QStringLiteral("hue-saturation")).contains(name)) {
        const QByteArray saved = savedPresetBlock(QStringLiteral("hue-saturation"), name);
        if (!saved.isEmpty()) {
            setBlock(saved);
        }
    }
}

void HueSaturationDialog::markCustom()
{
    const QSignalBlocker block(preset_);
    preset_->setCurrentIndex(preset_->findText(kCustom));
}

void HueSaturationDialog::armTool(CanvasTool tool, PickMode mode, bool on)
{
    if (tool == CanvasTool::Pick) {
        if (on) {
            activeTool_ = CanvasTool::Pick;
            pickMode_ = mode;
        } else if (activeTool_ == CanvasTool::Pick) {
            activeTool_ = CanvasTool::None;
        }
    } else if (tool == CanvasTool::OnImage) {
        if (on) {
            activeTool_ = CanvasTool::OnImage;
        } else if (activeTool_ == CanvasTool::OnImage) {
            activeTool_ = CanvasTool::None;
            onImageDragging_ = false;
        }
    }
    refreshCanvasBrush();
}

void HueSaturationDialog::refreshCanvasBrush()
{
    if (!tools()) {
        return;
    }
    if (activeTool_ == CanvasTool::None) {
        disarmCanvasTool();
        return;
    }
    if (activeTool_ == CanvasTool::Pick) {
        tools()->setCanvasBrush(
            [this](ToolController::CanvasBrushPhase phase, const QPointF& pos,
                   Qt::KeyboardModifiers mods) {
                if (phase == ToolController::CanvasBrushPhase::Press) {
                    samplePick(pos, mods);
                }
            });
        canvasToolArmed_ = true;
    } else if (activeTool_ == CanvasTool::OnImage) {
        tools()->setCanvasBrush(
            [this](ToolController::CanvasBrushPhase phase, const QPointF& pos,
                   Qt::KeyboardModifiers mods) {
                using Phase = ToolController::CanvasBrushPhase;
                if (phase == Phase::Press) {
                    onImagePress(pos, mods);
                } else if (phase == Phase::Drag) {
                    onImageDrag(pos);
                } else if (phase == Phase::Release) {
                    onImageRelease();
                }
            });
        canvasToolArmed_ = true;
    }
}

void HueSaturationDialog::disarmCanvasTool()
{
    if (canvasToolArmed_ && tools()) {
        tools()->setCanvasBrush({});
    }
    canvasToolArmed_ = false;
    onImageDragging_ = false;
}

int HueSaturationDialog::rangeSlotForHue(int hue) const
{
    int best = 0;
    double bestWeight = -1.0;
    for (int slot = 0; slot < 6; ++slot) {
        const QVector<int> band = bandForSlot(slot);
        const int left = rel360(band[0], band[1]);
        const int width = rel360(band[1], band[2]);
        const int right = rel360(band[2], band[3]);
        const int pos = rel360(band[0], hue);
        double weight = 0.0;
        if (pos < left && left > 0) {
            weight = double(pos) / left;
        } else if (pos <= left + width) {
            weight = 1.0;
        } else if (pos < left + width + right && right > 0) {
            weight = double(left + width + right - pos) / right;
        }
        if (weight > bestWeight) {
            bestWeight = weight;
            best = slot;
        }
    }
    return best;
}

void HueSaturationDialog::selectRange(int slot)
{
    if (!range_ || slot < 0 || slot >= 6) {
        return;
    }
    if (range_->currentIndex() != slot + 1) {
        range_->setCurrentIndex(slot + 1);
    }
}

void HueSaturationDialog::samplePick(const QPointF& pos, Qt::KeyboardModifiers mods)
{
    if (colorize_ && colorize_->isChecked()) {
        return;
    }
    const QColor color = originalColorAt(pos.toPoint());
    if (!color.isValid()) {
        return;
    }
    const int hue = color.hsvHue();
    if (hue < 0) {
        return;
    }
    PickMode mode = pickMode_;
    if (mods.testFlag(Qt::ShiftModifier)) {
        mode = PickMode::Add;
    } else if (mods.testFlag(Qt::AltModifier)) {
        mode = PickMode::Subtract;
    }
    const int slot = range_ && range_->currentIndex() > 0 ? range_->currentIndex() - 1
                                                          : rangeSlotForHue(hue);
    QVector<int> band = bandForSlot(slot);
    const int left = rel360(band[0], band[1]);
    const int width = rel360(band[1], band[2]);
    const int right = rel360(band[2], band[3]);
    QVector<int> next = band;
    if (mode == PickMode::Eyedropper) {
        const int mid = wrap360(band[1] + width / 2);
        const int shift = signedDelta(mid, hue);
        for (int& v : next) {
            v = wrap360(v + shift);
        }
    } else if (mode == PickMode::Add) {
        const int pos = rel360(band[1], hue);
        if (pos > width) {
            const int maxWidth = 360 - left - right;
            const int distToB = circularDistance(hue, band[1]);
            const int distToC = circularDistance(hue, band[2]);
            if (distToC <= distToB) {
                const int newWidth = std::clamp(pos, width, maxWidth);
                const int c = wrap360(band[1] + newWidth);
                next = {band[0], band[1], c, wrap360(c + right)};
            } else {
                const int newWidth = std::clamp(rel360(hue, band[2]), width, maxWidth);
                const int b = wrap360(band[2] - newWidth);
                next = {wrap360(b - left), b, band[2], band[3]};
            }
        }
    } else {
        const int total = left + width + right;
        const int pos = rel360(band[0], hue);
        if (pos < total) {
            if (pos < left) {
                next = {hue, band[1], band[2], band[3]};
            } else if (pos > left + width) {
                next = {band[0], band[1], band[2], hue};
            } else {
                const int distLeft = pos - left;
                const int distRight = left + width - pos;
                if (distLeft <= distRight) {
                    const int newA = wrap360(hue + 1);
                    const int newLeft = std::min(left, rel360(newA, band[2]));
                    next = {newA, wrap360(newA + newLeft), band[2], band[3]};
                } else {
                    const int newD = hue;
                    const int newRight = std::min(right, rel360(band[1], newD));
                    next = {band[0], band[1], wrap360(newD - newRight), newD};
                }
            }
        }
    }
    if (range_ && range_->currentIndex() != slot + 1) {
        selectRange(slot);
    }
    if (next != band) {
        editBand(slot, next);
    }
}

void HueSaturationDialog::onImagePress(const QPointF& pos, Qt::KeyboardModifiers mods)
{
    onImageHue_ = mods.testFlag(Qt::ControlModifier) || mods.testFlag(Qt::MetaModifier);
    onImageStart_ = pos;
    onImageDragging_ = true;
    onImageSlot_ = -1;
    const bool colorize = colorize_ && colorize_->isChecked();
    if (colorize) {
        const QString key = onImageHue_ ? QStringLiteral("colorizeHue")
                                        : QStringLiteral("colorizeSaturation");
        onImageStartValue_ = qRound(param(key));
        return;
    }
    const QColor color = originalColorAt(pos.toPoint());
    if (!color.isValid()) {
        onImageDragging_ = false;
        return;
    }
    const int hue = color.hsvHue();
    if (hue < 0) {
        onImageDragging_ = false;
        return;
    }
    const int slot = range_ && range_->currentIndex() > 0 ? range_->currentIndex() - 1
                                                          : rangeSlotForHue(hue);
    onImageSlot_ = slot;
    if (range_ && range_->currentIndex() != slot + 1) {
        selectRange(slot);
    }
    const QString key = paramKey(onImageHue_ ? kKeys[0] : kKeys[1]);
    onImageStartValue_ = qRound(param(key));
}

void HueSaturationDialog::onImageDrag(const QPointF& pos)
{
    if (!onImageDragging_) {
        return;
    }
    const bool colorize = colorize_ && colorize_->isChecked();
    const QString key = colorize
        ? (onImageHue_ ? QStringLiteral("colorizeHue")
                       : QStringLiteral("colorizeSaturation"))
        : paramKey(onImageHue_ ? kKeys[0] : kKeys[1]);
    const int dx = qRound(pos.x() - onImageStart_.x());
    int value = onImageStartValue_ + dx;
    if (colorize) {
        value = onImageHue_ ? wrap360(value) : std::clamp(value, 0, 100);
    } else if (onImageHue_) {
        value = std::clamp(value, -180, 180);
    } else {
        value = std::clamp(value, -100, 100);
    }
    if (qRound(param(key)) == value) {
        return;
    }
    if (setParam(key, value)) {
        markCustom();
        syncParamRow(onImageHue_ ? kKeys[0] : kKeys[1]);
    }
}

void HueSaturationDialog::onImageRelease()
{
    const bool dragged = onImageDragging_;
    onImageDragging_ = false;
    onImageSlot_ = -1;
    if (dragged) {
        loadRange();
    }
}

QWidget* HueSaturationDialog::controlForTest(const QString& key) const
{
    if (key == QLatin1String("preset")) {
        return preset_;
    }
    if (key == QLatin1String("range")) {
        return range_;
    }
    return findChild<QWidget*>(key);
}

} // namespace pictura

#include "moc_hue_saturation_dialog.cpp"
