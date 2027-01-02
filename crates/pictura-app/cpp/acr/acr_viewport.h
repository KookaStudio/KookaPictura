#pragma once

#include <QImage>
#include <QList>
#include <QRect>
#include <QTimer>
#include <QString>
#include <memory>
#include <functional>

namespace pictura
{

class PictureView;

int rawViewportLevel(QSize native, QRect frame, double dpr);
QRect rawViewportCrop(QRect frame, QRect area, QSize level);
QList<QRect> rawViewportCells(QRect crop, QSize level);

// One cache per side of a comparison. The displayed crop survives replacement
// of the request and its source cells until a complete new crop is available.
class AcrViewport
{
public:
    AcrViewport(PictureView& view, const QString& path, bool raw);
    ~AcrViewport();
    void request(const QString& text, int flags, QSize native, QRect frame, QRect area, double dpr);
    void cancel();
    bool complete() const;
    int submitted() const;
    const QImage& image() const;
    const QImage& display() const;
    QRectF target(QRect frame) const;
    std::function<void()> changed;

private:
    QTimer poll;
    struct State;
    std::unique_ptr<State> state_;
};

} // namespace pictura
