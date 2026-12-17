#pragma once

#include "adjustment_dialog.h"

#include <QtCore/QPointF>
#include <QtCore/QPointer>
#include <QtCore/QVector>

class QCheckBox;
class QComboBox;
class QToolButton;

namespace pictura {

class ColorRangeBar;

// Image > Adjustments > Hue/Saturation in CS6's layout: a Preset menu, the
// colour-range menu (Master, Reds … Magentas), Hue / Saturation / Lightness
// rows of label and number field over a slider, Colorize and Preview, the
// colour-range bars with four band handles, the eyedropper / add / subtract and
// on-image tools, and OK / Cancel down the right. Each range edits its own
// record; Colorize switches the sliders to absolute values. Ported from
// photorust's HueSaturationDialog.
class HueSaturationDialog : public AdjustmentDialog {
    Q_OBJECT

public:
    HueSaturationDialog(PictureView* view, const QByteArray& block, const QRect& visible,
                        QWidget* parent = nullptr);
    ~HueSaturationDialog() override;

    QWidget* controlForTest(const QString& key) const override;
    void reloadFromBlock() override;
    void setCanvasSampling(ToolController* tools) override;
    void done(int result) override;

protected:
    QString paramKey(const QString& key) const override;

private:
    enum class PickMode { Eyedropper, Add, Subtract };
    enum class CanvasTool { None, Pick, OnImage };

    void loadRange();
    void syncParamRow(const QString& key);
    void loadBand();
    void refreshRangeNames();
    void refreshControlsForMode();
    void applyPreset(int index);
    void markCustom();
    void setColorize(bool on);
    void applyBand(const QVector<int>& band);
    QVector<int> bandForSlot(int slot) const;
    int rangeSlotForHue(int hue) const;
    void selectRange(int slot);
    bool editBand(int slot, const QVector<int>& band);

    void armTool(CanvasTool tool, PickMode mode, bool on);
    void refreshCanvasBrush();
    void disarmCanvasTool();
    void samplePick(const QPointF& pos, Qt::KeyboardModifiers mods);
    void onImagePress(const QPointF& pos, Qt::KeyboardModifiers mods);
    void onImageDrag(const QPointF& pos);
    void onImageRelease();

    QComboBox* preset_ = nullptr;
    QComboBox* range_ = nullptr;
    ColorRangeBar* bar_ = nullptr;
    QCheckBox* colorize_ = nullptr;
    QToolButton* eyedropper_ = nullptr;
    QToolButton* addSample_ = nullptr;
    QToolButton* subtractSample_ = nullptr;
    QToolButton* onImage_ = nullptr;
    bool loading_ = false;
    bool canvasToolArmed_ = false;
    CanvasTool activeTool_ = CanvasTool::None;
    PickMode pickMode_ = PickMode::Eyedropper;
    bool onImageDragging_ = false;
    bool onImageHue_ = false;
    QPointF onImageStart_;
    int onImageStartValue_ = 0;
    int onImageSlot_ = -1;
};

} // namespace pictura
