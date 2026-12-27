#pragma once

#include <QtCore/QVector>
#include <QtGui/QColor>
#include <QtWidgets/QWidget>

namespace pictura {

// Custom-painted 256-level histogram: one or more overlaid channel curves.
// An interactive view reports the level or range under the pointer and asks
// for an uncached refresh on double-click (the Histogram panel, #515).
class HistogramView : public QWidget {
    Q_OBJECT

public:
    struct Series {
        QVector<quint32> bins;
        QColor color;
        // Drawn first with source-over blending, behind the active series.
        bool background = false;
    };

    explicit HistogramView(QWidget* parent = nullptr);

    void setSeries(const QVector<Series>& series, bool additive = true);
    void clear();
    // Drop the hovered level or dragged range, as for a new document.
    void resetPointer();
    void setInteractive(bool interactive);

    // Display level 0-255 under widget x.
    int levelAt(int x) const;

    int seriesCountForTest() const { return series_.size(); }
    QColor seriesColorForTest(int index) const;
    quint32 binForTest(int index) const
    {
        return series_.isEmpty() ? 0 : series_.first().bins.value(index);
    }

signals:
    // `first < 0` when nothing is pointed at; `first == last` is one level.
    void pointerChanged(int first, int last);
    void uncachedRefreshRequested();

protected:
    void keyPressEvent(QKeyEvent* event) override;
    void paintEvent(QPaintEvent* event) override;
    void mousePressEvent(QMouseEvent* event) override;
    void mouseMoveEvent(QMouseEvent* event) override;
    void mouseReleaseEvent(QMouseEvent* event) override;
    void mouseDoubleClickEvent(QMouseEvent* event) override;
    void leaveEvent(QEvent* event) override;

private:
    void point(int first, int last);

    QVector<Series> series_;
    bool additive_ = true;
    bool interactive_ = false;
    int anchor_ = -1;
    bool dragging_ = false;
    bool ranged_ = false;
    int first_ = -1;
    int last_ = -1;
};

} // namespace pictura
