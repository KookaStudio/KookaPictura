#pragma once

// The Camera Raw toolbar: the preview tools along the top of the preview area
// plus the rotate actions. Tools whose model is not implemented are present
// and disabled with a tooltip naming the gap.

#include "acr_tool.h"

#include <QtCore/QMap>
#include <QtWidgets/QWidget>

class QButtonGroup;
class QToolButton;

namespace pictura {

class AcrToolbar : public QWidget {
    Q_OBJECT

public:
    explicit AcrToolbar(QWidget* parent = nullptr);

    AcrTool activeTool() const { return active_; }
    void setActiveTool(AcrTool tool);
    QToolButton* buttonForTest(AcrTool tool) const;
    QToolButton* rotateButtonForTest(int direction) const;

signals:
    void toolChanged();

private:
    void addTool(AcrTool tool, const QString& iconId, const QString& name, const QString& tooltip);
    void addRotateButton(const QString& objectName, const QString& iconId, const QString& tooltip);

    QButtonGroup* group_ = nullptr;
    QMap<int, QToolButton*> buttons_;
    QToolButton* rotateCcw_ = nullptr;
    QToolButton* rotateCw_ = nullptr;
    AcrTool active_ = AcrTool::Zoom;
};

} // namespace pictura
