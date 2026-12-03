#pragma once

#include <QtCore/QPointF>
#include <QtGui/QColor>
#include <QtWidgets/QWidget>

class QToolButton;

namespace pictura {

class ImageView;
class ToolController;

class HudColorPicker final : public QWidget {
    Q_OBJECT

public:
    HudColorPicker(ImageView& canvas, ToolController& tools);
    ~HudColorPicker() override;

    void cancel();
    QColor candidate() const { return candidate_; }
    QRect shadeRect() const;
    QRect hueRect() const;

protected:
    bool eventFilter(QObject* watched, QEvent* event) override;
    void paintEvent(QPaintEvent* event) override;

private:
    enum class Axis { Hue, Shade };
    enum class PointerUse { None, Opening, Picking, Mode, Dismissal };

    bool start(const QMouseEvent& event);
    bool routePress(bool canvasTarget, QMouseEvent& event);
    bool routeMove(QMouseEvent& event);
    bool routeRelease(QMouseEvent& event);
    bool routeKey(QKeyEvent& event);
    void updateCandidate(const QPointF& point, Qt::KeyboardModifiers mods);
    void readColor(const QColor& color);
    void commitCandidate();
    void setMode(bool wheel);
    void clearPointer();

    ImageView& canvas_;
    ToolController& tools_;
    QToolButton* modeButton_ = nullptr;
    Qt::MouseButton button_ = Qt::NoButton;
    PointerUse pointerUse_ = PointerUse::None;
    QColor candidate_;
    float hue_ = 0.0f;
    float saturation_ = 0.0f;
    float brightness_ = 0.0f;
    float alpha_ = 1.0f;
    Axis lastAxis_ = Axis::Shade;
    Axis lockedAxis_ = Axis::Shade;
    bool active_ = false;
    bool wheel_ = false;
    bool spaceHeld_ = false;
    bool altReady_ = false;
    bool suppressContextMenu_ = false;
};

} // namespace pictura
