#pragma once

#include <QtCore/QString>
#include <QtWidgets/QWidget>

#include "api/layers_api.h"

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
                   const pictura::layers_api::LayerRow& row);
    void clear();

    bool layerMaskVisibleForTest() const;
    bool vectorMaskVisibleForTest() const;

signals:
    void changed();

private:
    PictureView* view_ = nullptr;
    QString path_;

    QWidget* maskSection_ = nullptr;
    QToolButton* maskEnable_ = nullptr;
    QToolButton* maskDisable_ = nullptr;
    QToolButton* maskLink_ = nullptr;
    QToolButton* maskUnlink_ = nullptr;
    QToolButton* maskDelete_ = nullptr;
    QToolButton* maskApply_ = nullptr;
    NumericField* maskDensity_ = nullptr;
    NumericField* maskFeather_ = nullptr;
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
