#pragma once

#include <QtCore/QPointF>
#include <QtGui/QColor>
#include <QtWidgets/QWidget>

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
    bool start(const QMouseEvent& event);
    bool routeKey(QKeyEvent& event);
    void updateCandidate(const QPointF& point, Qt::KeyboardModifiers mods);
    void readColor(const QColor& color);
    void end(bool commit);

    ImageView& canvas_;
    ToolController& tools_;
    Qt::MouseButton button_ = Qt::NoButton;
    QPointF lastPoint_;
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
