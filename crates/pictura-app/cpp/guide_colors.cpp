#include "guide_colors.h"

#include <QtCore/QCoreApplication>
#include <QtGui/QColor>
#include <QtGui/QIcon>
#include <QtGui/QPixmap>
#include <QtWidgets/QComboBox>

namespace pictura {

namespace {

struct NamedColor {
    const char* name;
    QColor color;
};

// CS6's guide colour presets. Cyan and Magenta were sampled from a CS6
// Preferences screenshot (#294) and Light Blue from its slice swatch.
// ponytail: the other presets are approximated in the same 74/255 family.
const NamedColor kGuideColors[] = {
    {QT_TRANSLATE_NOOP("pictura::PreferencesDialog", "Light Blue"), QColor(74, 113, 255)}, {QT_TRANSLATE_NOOP("pictura::PreferencesDialog", "Light Red"), QColor(255, 74, 74)},
    {QT_TRANSLATE_NOOP("pictura::PreferencesDialog", "Green"), QColor(74, 255, 74)},       {QT_TRANSLATE_NOOP("pictura::PreferencesDialog", "Medium Blue"), QColor(74, 74, 255)},
    {QT_TRANSLATE_NOOP("pictura::PreferencesDialog", "Yellow"), QColor(255, 255, 74)},     {QT_TRANSLATE_NOOP("pictura::PreferencesDialog", "Magenta"), QColor(255, 74, 255)},
    {QT_TRANSLATE_NOOP("pictura::PreferencesDialog", "Cyan"), QColor(74, 255, 255)},       {QT_TRANSLATE_NOOP("pictura::PreferencesDialog", "Light Gray"), QColor(192, 192, 192)},
    {QT_TRANSLATE_NOOP("pictura::PreferencesDialog", "Black"), QColor(0, 0, 0)},
};

QIcon swatchIcon(const QColor& color)
{
    QPixmap pixmap(12, 12);
    pixmap.fill(color);
    return QIcon(pixmap);
}

} // namespace

QComboBox* guideColorCombo(const QString& objectName, QWidget* parent)
{
    auto* combo = new QComboBox(parent);
    combo->setObjectName(objectName);
    for (const NamedColor& preset : kGuideColors) {
        combo->addItem(swatchIcon(preset.color),
                       QCoreApplication::translate("pictura::PreferencesDialog", preset.name),
                       preset.color);
    }
    combo->addItem(QCoreApplication::translate("pictura::PreferencesDialog", "Custom…"));
    return combo;
}

} // namespace pictura
