#pragma once

#include <QtCore/QString>
#include <QtWidgets/QWidget>

#include "api/layers_api.h"
#include "adjustment_target.h"

class QLabel;

class QToolButton;

namespace pictura {

class NumericField;
class PictureView;

// The Properties panel's Mask page: the layer-mask and vector-mask sections,
// shown from the header's Mask tab when the active layer carries a mask.
class PropertiesMaskPage : public QWidget {
    Q_OBJECT

public:
    explicit PropertiesMaskPage(QWidget* parent = nullptr);

    void setTarget(PictureView* view, const QString& path,
                   const pictura::layers_api::LayerRow& row, AdjustmentTarget target);
    QWidget* footer() const { return footer_; }
    void restoreSelection();
    void clear();

    bool layerMaskVisibleForTest() const;
    bool vectorMaskVisibleForTest() const;

signals:
    void maskColorRangeRequested();
    void changed();
    void commandRequested(const QString& command);
    void targetRequested(AdjustmentTarget target);

private:
    PictureView* view_ = nullptr;
    AdjustmentTarget target_ = AdjustmentTarget::Content;
    bool hasMask_ = false;
    bool hasVector_ = false;
    QLabel* thumbnail_ = nullptr;
    QLabel* title_ = nullptr;
    QToolButton* layerTab_ = nullptr;
    QToolButton* vectorTab_ = nullptr;
    QWidget* footer_ = nullptr;
    QWidget* refine_ = nullptr;
    QToolButton* load_ = nullptr;

    QWidget* maskSection_ = nullptr;
    QToolButton* maskEnable_ = nullptr;
    QToolButton* maskDisable_ = nullptr;
    QToolButton* maskLink_ = nullptr;
    QToolButton* maskUnlink_ = nullptr;
    QToolButton* maskDelete_ = nullptr;
    QToolButton* maskApply_ = nullptr;
    NumericField* maskDensity_ = nullptr;
    NumericField* maskFeather_ = nullptr;
    QToolButton* maskRange_ = nullptr;
    QToolButton* maskInvert_ = nullptr;

    QWidget* vectorMaskSection_ = nullptr;
    QToolButton* vectorMaskEnable_ = nullptr;
    QToolButton* vectorMaskDisable_ = nullptr;
    QToolButton* vectorMaskLink_ = nullptr;
    QToolButton* vectorMaskUnlink_ = nullptr;
    QToolButton* vectorMaskDelete_ = nullptr;
    QToolButton* vectorMaskRasterize_ = nullptr;
    NumericField* vectorMaskDensity_ = nullptr;
    NumericField* vectorMaskFeather_ = nullptr;
};

} // namespace pictura
