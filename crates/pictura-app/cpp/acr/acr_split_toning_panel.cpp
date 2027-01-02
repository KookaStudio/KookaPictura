#include "acr_panels.h"
#include "acr_settings.h"

#include "theme.h"

#include <QtGui/QColor>
#include <QtGui/QMouseEvent>
#include <QtGui/QKeyEvent>
#include <QtWidgets/QVBoxLayout>
#include <QtWidgets/QLabel>

namespace pictura {

namespace {
// A smooth hue wheel, red back to red, for the Hue tracks.
QList<QColor> hueRamp()
{
    QList<QColor> stops;
    for (int i = 0; i <= 12; ++i) {
        stops.append(QColor::fromHsv((i * 30) % 360, 255, 255));
    }
    return stops;
}

// A Saturation track runs from neutral grey to the hue its slider pairs with.
QList<QColor> saturationRamp(int hue)
{
    return {Theme::panelColor().darker(135), QColor::fromHsv(hue % 360, 255, 255)};
}
} // namespace

AcrSplitToningPanel::AcrSplitToningPanel(AcrSettings* settings, QWidget* parent)
    : AcrPanel(settings, parent)
{
    auto* column = new QVBoxLayout(this);
    column->setContentsMargins(0, 0, 0, 0);

    addSection(column, tr("Highlights"));
    auto* highlightHue =
        addSlider(column, acr::ToningHighlightHue, tr("Hue"), 0, 360, 0, 0, hueRamp());
    auto* highlightSat = addSlider(column, acr::ToningHighlightSat, tr("Saturation"), 0, 100, 0, 0);

    addSection(column, tr("Balance"));
    addSlider(column, acr::ToningBalance, tr("Balance"), -100, 100, 0, 0);

    addSection(column, tr("Shadows"));
    auto* shadowHue = addSlider(column, acr::ToningShadowHue, tr("Hue"), 0, 360, 0, 0, hueRamp());
    auto* shadowSat = addSlider(column, acr::ToningShadowSat, tr("Saturation"), 0, 100, 0, 0);

    const auto syncRamp = [](AcrSlider* hue, AcrSlider* sat) {
        sat->setRamp(saturationRamp(qRound(hue->value()) % 360));
    };
    connect(highlightHue, &AcrSlider::valueChanged, this,
            [highlightHue, highlightSat, syncRamp]() { syncRamp(highlightHue, highlightSat); });
    connect(shadowHue, &AcrSlider::valueChanged, this,
            [shadowHue, shadowSat, syncRamp]() { syncRamp(shadowHue, shadowSat); });
    syncRamp(highlightHue, highlightSat);
    syncRamp(shadowHue, shadowSat);

    for (auto* slider : {highlightHue, shadowHue,
                         findChild<AcrSlider*>(QString::fromLatin1(acr::ToningBalance))}) {
        slider->installEventFilter(this);
        auto* field = slider->findChild<QDoubleSpinBox*>();
        field->installEventFilter(this);
        if (auto* label = slider->findChild<QLabel*>())
            label->installEventFilter(this);
        slider->setToolTip(tr("Alt-drag to preview at full saturation"));
    }
    column->addStretch(1);
}

QString AcrSplitToningPanel::previewText() const
{
    if (inspecting_.isEmpty())
        return settings_->encode();
    auto preview = *settings_;
    if (inspecting_ != acr::ToningShadowHue)
        preview.setInt(acr::ToningHighlightSat, 100);
    if (inspecting_ != acr::ToningHighlightHue)
        preview.setInt(acr::ToningShadowSat, 100);
    return preview.encode();
}

bool AcrSplitToningPanel::eventFilter(QObject* watched, QEvent* event)
{
    const auto old = inspecting_;
    auto* slider = qobject_cast<AcrSlider*>(watched);
    if (!slider)
        slider = qobject_cast<AcrSlider*>(watched->parent());
    if (!slider)
        return false;
    const auto key = slider->objectName().toLatin1();
    if (event->type() == QEvent::MouseButtonPress || event->type() == QEvent::MouseMove) {
        auto* mouse = static_cast<QMouseEvent*>(event);
        if (mouse->buttons().testFlag(Qt::LeftButton)) {
            inspecting_ = mouse->modifiers().testFlag(Qt::AltModifier) ? key : QByteArray();
        }
    } else if (key == inspecting_ &&
               (event->type() == QEvent::MouseButtonRelease || event->type() == QEvent::Hide ||
                event->type() == QEvent::WindowDeactivate || event->type() == QEvent::UngrabMouse ||
                event->type() == QEvent::FocusOut ||
                (event->type() == QEvent::KeyRelease &&
                 static_cast<QKeyEvent*>(event)->key() == Qt::Key_Alt))) {
        inspecting_.clear();
    }
    if (old != inspecting_)
        emit changed();
    return AcrPanel::eventFilter(watched, event);
}

void AcrSplitToningPanel::reloadFromSettings()
{
    AcrPanel::reloadFromSettings();
    const auto refresh = [this](const QByteArray& hueKey, const QByteArray& satKey) {
        auto* sat = findChild<AcrSlider*>(QString::fromLatin1(satKey));
        const auto* hue = findChild<AcrSlider*>(QString::fromLatin1(hueKey));
        sat->setRamp(saturationRamp(qRound(hue->value())));
    };
    refresh(acr::ToningHighlightHue, acr::ToningHighlightSat);
    refresh(acr::ToningShadowHue, acr::ToningShadowSat);
}

} // namespace pictura
