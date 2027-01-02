#pragma once

// The ACR histogram: the RGB channels of the previewed image over a themed plot,
// with a per-channel readout beneath.

#include <QtCore/QString>
#include <QtGui/QImage>
#include <QtWidgets/QWidget>

#include <array>

class QLabel;
class QToolButton;

namespace pictura {

class HistogramView;

// A 256-bin luminance histogram of `image`, used by the histogram and the tone
// curve's parametric graph.
std::array<int, 256> acrLumaBins(const QImage& image);

class AcrHistogram : public QWidget {
    Q_OBJECT

public:
    explicit AcrHistogram(QWidget* parent = nullptr);

    void placeClippingButtons(QToolButton* shadows, QToolButton* highlights);
    void setImage(const QImage& image);
    void clear();

    // The camera exposure readout beside the RGB values, one line each. An
    // empty line is hidden.
    void setExposureInfo(const QString& top, const QString& bottom);
    // Show the hovered pixel's values; a negative channel restores the average.
    void setPickerColor(int r, int g, int b);

    int seriesCountForTest() const;
    QString readoutForTest() const;

private:
    HistogramView* view_ = nullptr;
    QLabel* readout_ = nullptr;
    QLabel* exposureTop_ = nullptr;
    QLabel* exposureBottom_ = nullptr;
    QString defaultReadout_;
    bool pickerActive_ = false;
};

} // namespace pictura
