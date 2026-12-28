#include "variations_dialog.h"
#include "panels/jump_slider.h"
#include "frame.h"

#include "image_view.h"

#include "api/filters_bridge.h"

#include <QtCore/QCoreApplication>
#include <QtGui/QIcon>
#include <QtGui/QPixmap>
#include <QtWidgets/QButtonGroup>
#include <QtWidgets/QCheckBox>
#include <QtWidgets/QDialogButtonBox>
#include <QtWidgets/QGridLayout>
#include <QtWidgets/QHBoxLayout>
#include <QtWidgets/QLabel>
#include <QtWidgets/QMainWindow>
#include <QtWidgets/QRadioButton>
#include <QtWidgets/QStatusBar>
#include <QtWidgets/QToolButton>
#include <QtWidgets/QVBoxLayout>

#include <algorithm>
#include <cmath>

namespace pictura {

namespace {

constexpr int kThumbSide = 120;

// Complementary channel vectors for the six colour thumbnails, in percent per
// click. The same approximation is documented in docs/04-image-ops/adjustments/
// variations.md.
constexpr double kDirections[6][3] = {
    {0.0, 1.0, 0.0},   // More Green
    {0.0, 0.0, -1.0},  // More Yellow
    {-1.0, 0.0, 0.0},  // More Cyan
    {1.0, 0.0, 0.0},   // More Red
    {0.0, 0.0, 1.0},   // More Blue
    {0.0, -1.0, 0.0},  // More Magenta
};

const char* const kColorLabels[6] = {
    "More Green", "More Yellow", "More Cyan", "More Red", "More Blue", "More Magenta",
};

const char* const kColorNames[6] = {
    "variationMoreGreen", "variationMoreYellow", "variationMoreCyan",
    "variationMoreRed",   "variationMoreBlue",   "variationMoreMagenta",
};

void addClamped(double& value, double delta)
{
    value = std::clamp(value + delta, -100.0, 100.0);
}

QToolButton* makeThumb(QWidget* parent, const QString& name, const QString& text)
{
    auto* button = new QToolButton(parent);
    button->setObjectName(name);
    button->setText(text);
    button->setToolButtonStyle(Qt::ToolButtonTextUnderIcon);
    button->setIconSize(QSize(96, 72));
    button->setFixedSize(126, 108);
    button->setAutoRaise(true);
    return button;
}

} // namespace

bool VariationsDialog::hasOriginalDocument() const
{
    return view_ && view_->has_document() && view_->document_generation() == documentGeneration_;
}

bool VariationsDialog::hasActiveOrigin() const
{
    if (!hasOriginalDocument()) {
        return false;
    }
    auto* frame = parentWidget() ? qobject_cast<PicturaMainWindow*>(parentWidget()->window()) : nullptr;
    return !frame || frame->activeView() == view_;
}

VariationsDialog::VariationsDialog(PictureView* view, ImageView* canvas, QWidget* parent,
                                   const QList<double>& initial)
    : QDialog(parent)
    , view_(view)
    , documentGeneration_(view ? view->document_generation() : 0)
    , canvas_(canvas)
{
    if (initial.size() == 13
        && std::all_of(initial.cbegin(), initial.cend(), [](double value) {
               return std::isfinite(value) && value >= -100.0 && value <= 100.0;
           })) {
        for (int band = 0; band < 3; ++band) {
            const int at = band * 4;
            for (int c = 0; c < 3; ++c) {
                bands_[band].color[c] = initial.at(at + c);
            }
            bands_[band].lightness = initial.at(at + 3);
        }
        saturation_ = initial.at(12);
    }
    setObjectName(QStringLiteral("variationsDialog"));
    setWindowTitle(tr("Variations"));
    buildUi();
    if (hasActiveOrigin()) {
        originalImage_ = image_variations_thumbnail(*view_, zeroValues(), kThumbSide, false);
        if (originalButton_) {
            originalButton_->setIcon(QIcon(QPixmap::fromImage(originalImage_)));
        }
    }
    updateModeUi();
    refreshThumbnails();
    if (!initial.isEmpty() && preview_ && preview_->isChecked()) {
        applyPreview();
    }
}

VariationsDialog::~VariationsDialog()
{
    cancelPreview();
}

void VariationsDialog::buildUi()
{
    auto* outer = new QHBoxLayout(this);
    outer->setContentsMargins(12, 12, 12, 12);
    outer->setSpacing(16);

    auto* grid = new QGridLayout;
    grid->setSpacing(6);
    originalButton_ = makeThumb(this, QStringLiteral("variationOriginal"), tr("Original"));
    originalButton_->setFocusPolicy(Qt::NoFocus);
    grid->addWidget(originalButton_, 0, 0, Qt::AlignCenter);
    currentButton_ = makeThumb(this, QStringLiteral("variationCurrentPick"), tr("Current Pick"));
    currentButton_->setFocusPolicy(Qt::NoFocus);
    grid->addWidget(currentButton_, 0, 2, Qt::AlignCenter);

    const int positions[6][2] = {{1, 1}, {1, 2}, {2, 0}, {2, 3}, {3, 1}, {3, 2}};
    for (int i = 0; i < 6; ++i) {
        QToolButton* button = makeThumb(
            this, QString::fromLatin1(kColorNames[i]),
            QCoreApplication::translate("PicturaUi", kColorLabels[i]));
        colorButtons_[i] = button;
        grid->addWidget(button, positions[i][0], positions[i][1], Qt::AlignCenter);
        connect(button, &QToolButton::clicked, this, [this, i]() { clickColor(i); });
    }

    lighterButton_ = makeThumb(this, QStringLiteral("variationLighter"), tr("Lighter"));
    grid->addWidget(lighterButton_, 4, 1, Qt::AlignCenter);
    darkerButton_ = makeThumb(this, QStringLiteral("variationDarker"), tr("Darker"));
    grid->addWidget(darkerButton_, 4, 2, Qt::AlignCenter);
    connect(lighterButton_, &QToolButton::clicked, this, [this]() { clickLower(0); });
    connect(darkerButton_, &QToolButton::clicked, this, [this]() { clickLower(1); });
    outer->addLayout(grid, 1);

    auto* right = new QVBoxLayout;
    right->setSpacing(8);
    auto* toneLabel = new QLabel(tr("Adjust:"), this);
    right->addWidget(toneLabel);

    auto* group = new QButtonGroup(this);
    group->setExclusive(true);
    const auto addRadio = [&](const QString& name, const QString& text) {
        auto* radio = new QRadioButton(text, this);
        radio->setObjectName(name);
        group->addButton(radio);
        right->addWidget(radio);
        return radio;
    };
    shadowsButton_ = addRadio(QStringLiteral("variationShadows"), tr("Shadows"));
    midtonesButton_ = addRadio(QStringLiteral("variationMidtones"), tr("Midtones"));
    highlightsButton_ = addRadio(QStringLiteral("variationHighlights"), tr("Highlights"));
    saturationButton_ = addRadio(QStringLiteral("variationSaturation"), tr("Saturation"));
    midtonesButton_->setChecked(true);
    for (QRadioButton* radio : {shadowsButton_, midtonesButton_, highlightsButton_, saturationButton_}) {
        connect(radio, &QRadioButton::toggled, this, [this](bool checked) {
            if (!checked) {
                return;
            }
            updateModeUi();
            refreshThumbnails();
        });
    }

    auto* fineRow = new QHBoxLayout;
    fineRow->addWidget(new QLabel(tr("Fine"), this));
    fineCoarse_ = new JumpSlider(Qt::Horizontal, this);
    fineCoarse_->setObjectName(QStringLiteral("variationFineCoarse"));
    fineCoarse_->setRange(1, 10);
    fineCoarse_->setValue(5);
    fineRow->addWidget(fineCoarse_, 1);
    fineRow->addWidget(new QLabel(tr("Coarse"), this));
    right->addLayout(fineRow);
    connect(fineCoarse_, &QSlider::valueChanged, this, [this]() { refreshThumbnails(); });

    showClipping_ = new QCheckBox(tr("Show Clipping"), this);
    showClipping_->setObjectName(QStringLiteral("variationShowClipping"));
    right->addWidget(showClipping_);
    connect(showClipping_, &QCheckBox::toggled, this, [this]() { refreshThumbnails(); });

    right->addStretch(1);
    preview_ = new QCheckBox(tr("Preview"), this);
    preview_->setObjectName(QStringLiteral("variationPreview"));
    preview_->setChecked(true);
    right->addWidget(preview_);
    connect(preview_, &QCheckBox::toggled, this, [this](bool on) {
        if (on) {
            applyPreview();
        } else {
            cancelPreview();
        }
        refreshThumbnails();
    });

    auto* buttons = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel, this);
    connect(buttons, &QDialogButtonBox::accepted, this, &VariationsDialog::accept);
    connect(buttons, &QDialogButtonBox::rejected, this, &VariationsDialog::reject);
    right->addWidget(buttons);
    outer->addLayout(right);
}

bool VariationsDialog::saturationMode() const
{
    return saturationButton_ && saturationButton_->isChecked();
}

int VariationsDialog::activeBand() const
{
    if (shadowsButton_ && shadowsButton_->isChecked()) {
        return 0;
    }
    if (highlightsButton_ && highlightsButton_->isChecked()) {
        return 2;
    }
    return 1;
}

void VariationsDialog::updateModeUi()
{
    const bool saturation = saturationMode();
    if (lighterButton_) {
        lighterButton_->setText(saturation ? tr("Less Saturated") : tr("Lighter"));
    }
    if (darkerButton_) {
        darkerButton_->setText(saturation ? tr("More Saturated") : tr("Darker"));
    }
    for (QToolButton* button : colorButtons_) {
        if (button) {
            button->setEnabled(!saturation);
        }
    }
}

QList<double> VariationsDialog::zeroValues() const
{
    QList<double> out;
    for (int i = 0; i < 13; ++i) {
        out.append(0.0);
    }
    return out;
}

QList<double> VariationsDialog::values() const
{
    QList<double> out;
    for (const BandState& band : bands_) {
        out << band.color[0] << band.color[1] << band.color[2] << band.lightness;
    }
    out << saturation_;
    return out;
}

QList<double> VariationsDialog::valuesForTest() const
{
    return values();
}

QList<double> VariationsDialog::stepValues(int colorDirection, int lowerWhich) const
{
    QList<double> out = zeroValues();
    const double step = fineCoarse_ ? double(fineCoarse_->value()) : 5.0;
    if (colorDirection >= 0 && !saturationMode()) {
        const int at = activeBand() * 4;
        for (int c = 0; c < 3; ++c) {
            out[at + c] = kDirections[colorDirection][c] * step;
        }
    } else if (lowerWhich >= 0) {
        if (saturationMode()) {
            out[12] = (lowerWhich == 0 ? -step : step);
        } else {
            out[activeBand() * 4 + 3] = (lowerWhich == 0 ? step : -step);
        }
    }
    return out;
}

void VariationsDialog::clickColor(int direction)
{
    if (saturationMode() || direction < 0 || direction >= 6) {
        return;
    }
    BandState& band = bands_[activeBand()];
    const double step = fineCoarse_ ? double(fineCoarse_->value()) : 5.0;
    for (int c = 0; c < 3; ++c) {
        addClamped(band.color[c], kDirections[direction][c] * step);
    }
    applyChange();
}

void VariationsDialog::clickLower(int which)
{
    const double step = fineCoarse_ ? double(fineCoarse_->value()) : 5.0;
    if (saturationMode()) {
        addClamped(saturation_, which == 0 ? -step : step);
    } else {
        addClamped(bands_[activeBand()].lightness, which == 0 ? step : -step);
    }
    applyChange();
}

void VariationsDialog::applyChange()
{
    if (preview_ && preview_->isChecked()) {
        applyPreview();
    } else {
        cancelPreview();
    }
    refreshThumbnails();
}

void VariationsDialog::applyPreview()
{
    if (!hasActiveOrigin()) {
        cancelPreview();
        return;
    }
    const QRect visible =
        canvas_ ? canvas_->visibleDocumentRect().toAlignedRect() : QRect();
    if (image_variations_preview(*view_, values(), visible.x(), visible.y(),
                                 visible.width(), visible.height())) {
        previewing_ = true;
    } else {
        cancelPreview();
    }
}

void VariationsDialog::cancelPreview()
{
    if (hasOriginalDocument() && previewing_) {
        filter_preview_cancel(*view_);
    }
    previewing_ = false;
}

void VariationsDialog::refreshThumbnails()
{
    if (!hasActiveOrigin()) {
        return;
    }
    const QList<double> base = values();
    const bool clipping = showClipping_ && showClipping_->isChecked();
    const auto thumb = [&](const QList<double>& delta) {
        QList<double> total = base;
        for (int i = 0; i < 13; ++i) {
            total[i] = std::clamp(total[i] + delta[i], -100.0, 100.0);
        }
        return image_variations_thumbnail(*view_, total, kThumbSide, clipping);
    };

    const QImage current = thumb(zeroValues());
    if (currentButton_) {
        currentButton_->setIcon(QIcon(QPixmap::fromImage(current)));
    }
    for (int i = 0; i < 6; ++i) {
        if (!colorButtons_[i]) {
            continue;
        }
        const QImage image =
            saturationMode() ? current : thumb(stepValues(i, -1));
        colorButtons_[i]->setIcon(QIcon(QPixmap::fromImage(image)));
    }
    if (lighterButton_) {
        lighterButton_->setIcon(QIcon(QPixmap::fromImage(thumb(stepValues(-1, 0)))));
    }
    if (darkerButton_) {
        darkerButton_->setIcon(QIcon(QPixmap::fromImage(thumb(stepValues(-1, 1)))));
    }
}

void VariationsDialog::accept()
{
    if (!hasActiveOrigin()) {
        cancelPreview();
        QDialog::reject();
        return;
    }
    const QList<double> current = values();
    const bool identity = std::all_of(current.cbegin(), current.cend(),
                                      [](double value) { return value == 0.0; });
    if (identity) {
        cancelPreview();
        QDialog::accept();
        return;
    }
    if (image_variations_apply(*view_, current)) {
        previewing_ = false;
        QDialog::accept();
        return;
    }
    const QString reason = filter_last_error(*view_);
    const QString message = reason.isEmpty()
        ? tr("Could not apply Variations.")
        : tr("Could not apply Variations: %1").arg(reason);
    if (auto* window = parentWidget()
            ? qobject_cast<QMainWindow*>(parentWidget()->window())
            : nullptr) {
        window->statusBar()->showMessage(message, 6000);
    }
    cancelPreview();
    QDialog::reject();
}

void VariationsDialog::reject()
{
    cancelPreview();
    QDialog::reject();
}

} // namespace pictura

#include "moc_variations_dialog.cpp"
