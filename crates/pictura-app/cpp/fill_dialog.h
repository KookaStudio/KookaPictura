#pragma once

#include "preset_store.h"
#include <QtGui/QColor>
#include <QtWidgets/QCheckBox>
#include <QtWidgets/QComboBox>
#include <QtWidgets/QDialog>
#include <QtWidgets/QDoubleSpinBox>
#include <QtWidgets/QSpinBox>

class QToolButton;

namespace pictura {

// Photoshop's Edit > Fill: Contents (foreground / background / Color / Black /
// 50% Gray / White / Pattern / History), a Blending group (Mode, Opacity), and
// Preserve Transparency. Ported from photorust's FillDialog. Built with
// `pathRendering` it is the Paths panel's Fill Path dialog, which adds a
// Rendering group (Feather Radius, Anti-alias).
//
// CS6's Content-Aware source is shown disabled: the engine has no Content-Aware
// fill. The Mode list is the Brush modes the fill engine honours (Normal,
// Dissolve, Behind, Clear).
class FillDialog : public QDialog {
    Q_OBJECT

public:
    explicit FillDialog(const QColor& foreground, const QColor& background,
                        QWidget* parent = nullptr, bool pathRendering = false);

    QColor fillColor() const;
    // One of "normal", "dissolve", "behind", "clear".
    QString blendMode() const;
    int opacity() const;
    bool preserveTransparency() const;
    bool isPatternFill() const;
    // Foreground Color, which a repeated Fill Path reads afresh.
    bool usesForeground() const;
    // History: the History Brush's source state.
    bool isHistoryFill() const;
    // The Rendering group; 0 px and anti-aliased without one.
    double feather() const;
    bool antiAlias() const;
    int selectedPatternIndex() const;
    QByteArray selectedPatternBytes() const;
    int script() const;

private:
    void onContentsChanged(int index);
    void buildPatternGrid();
    void chooseColor();

    QComboBox* contents_ = nullptr;
    QComboBox* mode_ = nullptr;
    QSpinBox* opacity_ = nullptr;
    QCheckBox* preserveTransparency_ = nullptr;
    QDoubleSpinBox* feather_ = nullptr;
    QCheckBox* antiAlias_ = nullptr;
    QToolButton* patternSwatch_ = nullptr;
    QWidget* patternPopup_ = nullptr;
    QCheckBox* scripted_ = nullptr;
    QComboBox* script_ = nullptr;
    PresetRows patterns_;

    QColor foreground_;
    QColor background_;
    QColor customColor_;
    int selectedPattern_ = 0;
};

} // namespace pictura
