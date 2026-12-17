#pragma once

#include "adjustment_dialog.h"

#include <QtCore/QVector>

class QCheckBox;

namespace pictura {

// An Image > Adjustments dialog of stacked value rows in CS6's layout: each
// row a label with its number field above a full-width slider, Preview under
// them, and OK / Cancel (plus any extra buttons) down the right. Brightness/
// Contrast and Vibrance use it; a page with `useLegacy` (Brightness/Contrast)
// also gets Photoshop's Use Legacy check beside Preview. Ported from
// photorust's BrightnessContrastDialog / VibranceDialog.
class SliderDialog : public AdjustmentDialog {
    Q_OBJECT

public:
    struct Row {
        QString label;
        QString key;
    };

    SliderDialog(PictureView* view, const QByteArray& block, const QRect& visible,
                 const QString& title, const QVector<Row>& rows,
                 const QStringList& extraButtons = {}, QWidget* parent = nullptr);

    QWidget* controlForTest(const QString& key) const override;
    void reloadFromBlock() override;

private:
    void applyAuto() override;

    QVector<Row> rows_;
    QCheckBox* legacy_ = nullptr;
};

} // namespace pictura
