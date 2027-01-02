#include "acr_panels.h"
#include "acr_panel_icons.h"
#include <QtWidgets/QHBoxLayout>
#include "acr_settings.h"

#include <QtGui/QColor>
#include <QtWidgets/QLabel>
#include <QtWidgets/QVBoxLayout>

namespace pictura {

namespace {
const QList<QColor> kPurpleHues = {
    QColor(0, 159, 184), QColor(37, 89, 175), QColor(166, 88, 225),
    QColor(215, 72, 152), QColor(163, 91, 29)};
const QList<QColor> kGreenHues = {
    QColor(163, 91, 29), QColor(101, 139, 23), QColor(0, 190, 79),
    QColor(15, 160, 155), QColor(15, 120, 171)};

QLabel* cue(RawGlyph glyph, const QString& name, const QString& text, QWidget* parent)
{
    auto* label = new QLabel(parent);
    label->setObjectName(name);
    label->setToolTip(text);
    label->setAccessibleName(text);
    const int size = Theme::scaled(18);
    label->setPixmap(rawGlyph(glyph).pixmap(size, size));
    return label;
}

const QList<QColor> kPurpleRamp = {QColor(0x33, 0x33, 0x33), QColor(0x9b, 0x4f, 0xc0)};
const QList<QColor> kGreenRamp = {QColor(0x33, 0x33, 0x33), QColor(0x3f, 0xae, 0x4a)};
} // namespace

AcrLensPanel::AcrLensPanel(AcrSettings* settings, QWidget* parent)
    : AcrPanel(settings, parent)
{
    auto* column = new QVBoxLayout(this);
    column->setContentsMargins(0, 0, 0, 0);

    auto* banner = new QLabel(tr("Upright has moved to the new Transform tool."), this);
    banner->setWordWrap(true);
    auto* note = new QHBoxLayout;
    note->setContentsMargins(Theme::scaled(28), 4, Theme::scaled(28), 4);
    note->addWidget(cue(RawGlyph::Info, QStringLiteral("acrLensInfo"), tr("Information"), this));
    note->addWidget(banner, 1);
    column->addLayout(note);

    addSection(column, tr("Distortion"));
    auto* distortion = new QHBoxLayout;
    distortion->addWidget(cue(RawGlyph::Barrel, QStringLiteral("acrBarrel"),
                              tr("Barrel distortion"), this), 0, Qt::AlignBottom);
    auto* amount = new QVBoxLayout;
    const QColor grey(144, 144, 144);
    addSlider(amount, acr::Distortion, tr("Amount"), -100, 100, 0, 0, {grey, grey});
    distortion->addLayout(amount, 1);
    distortion->addWidget(cue(RawGlyph::Pincushion, QStringLiteral("acrPincushion"),
                              tr("Pincushion distortion"), this), 0, Qt::AlignBottom);
    column->addLayout(distortion);

    addSection(column, tr("Defringe"));
    addSlider(column, acr::DefringePurpleAmount, tr("Purple Amount"), 0, 100, 0, 0, kPurpleRamp);
    addRangeSlider(column, acr::DefringePurpleHueLo, acr::DefringePurpleHueHi, tr("Purple Hue"), 0,
                   100, 0, 30, 70, kPurpleHues);
    column->addSpacing(Theme::scaled(8));
    addSlider(column, acr::DefringeGreenAmount, tr("Green Amount"), 0, 100, 0, 0, kGreenRamp);
    addRangeSlider(column, acr::DefringeGreenHueLo, acr::DefringeGreenHueHi, tr("Green Hue"), 0, 100,
                   0, 40, 60, kGreenHues);

    addSection(column, tr("Vignetting"));
    vignette_ = addSlider(column, acr::LensVignetteAmount, tr("Amount"), -100, 100, 0, 0,
                          {Qt::black, Qt::white});
    midpoint_ = addSlider(column, acr::LensVignetteMidpoint, tr("Midpoint"), 0, 100, 0, 50,
                          {grey, grey});
    for (auto* slider : findChildren<AcrSlider*>()) {
        slider->setValueFill(false);
    }
    midpoint_->setEnabled(vignette_->value() != 0);
    connect(vignette_, &AcrSlider::valueChanged, this, [this] {
        midpoint_->setEnabled(vignette_->value() != 0);
    });

    column->addStretch(1);
}

void AcrLensPanel::reloadFromSettings()
{
    AcrPanel::reloadFromSettings();
    midpoint_->setEnabled(vignette_->value() != 0);
}

} // namespace pictura
