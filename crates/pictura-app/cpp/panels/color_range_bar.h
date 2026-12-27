#pragma once

#include <QtCore/QVector>
#include <QtWidgets/QWidget>

class QMouseEvent;
class QPainter;
class QPaintEvent;

namespace pictura {

// The Hue/Saturation dialog's two spectrum bars with the four range handles:
// outer triangles for fall-off and inner bars for the range width. Dragging an
// outer triangle changes only fall-off; dragging an inner handle or the
// fall-off region changes the range while preserving fall-off; dragging the
// centre moves the band; Ctrl/Cmd-dragging re-centres it on the pointer.
class ColorRangeBar : public QWidget {
    Q_OBJECT

public:
    explicit ColorRangeBar(QWidget* parent = nullptr);

    void setHueShift(int degrees);
    void setBand(const QVector<int>& band);
    void setEditable(bool editable);
    QVector<int> band() const { return band_; }

    QSize sizeHint() const override;

signals:
    void bandChanged(const QVector<int>& band);
    void gestureStarted();
    void gestureEnded();

protected:
    void keyPressEvent(QKeyEvent* event) override;
    void paintEvent(QPaintEvent* event) override;
    void mousePressEvent(QMouseEvent* event) override;
    void mouseMoveEvent(QMouseEvent* event) override;
    void mouseReleaseEvent(QMouseEvent* event) override;

private:
    enum class Drag { None, OuterLeft, InnerLeft, InnerRight, OuterRight, Move, Recenter };

    int degreeAt(int x) const;
    int xForDegree(int degree) const;
    int hitHandle(int x) const;
    void applyDrag(int x);
    void adjustBand(Drag mode, const QVector<int>& initial, int start, int current);
    void describeBand();
    void paintBar(QPainter& p, int y, int height, int shift);

    static int wrap(int degree);
    static int rel(int from, int to);
    static void spans(const QVector<int>& band, int& left, int& width, int& right);
    static QVector<int> fromSpans(int a, int left, int width, int right);

    QVector<int> band_;
    int keyboardHandle_ = 0;
    int hueShift_ = 0;
    bool editable_ = false;
    Drag drag_ = Drag::None;
    int pressDegree_ = 0;
    QVector<int> pressBand_;
};

} // namespace pictura
