#pragma once

#include <QtCore/QList>
#include <QtCore/QPointer>
#include <QtGui/QImage>
#include <QtWidgets/QDialog>

class QCheckBox;
class QRadioButton;
class QSlider;
class QToolButton;

namespace pictura {

class ImageView;
class PictureView;

// Image > Adjustments > Variations (#1859): CS6's thumbnail-grid dialog.
// Original / Current Pick and the eight clickable variation thumbnails are
// rendered by the approximated engine kernel; clicking a thumbnail accumulates
// one Fine-Coarse step in the selected tone band (or changes saturation in
// Saturation mode). Preview updates the canvas without history; OK commits one
// "Variations" state inside the selection; Cancel restores the layer exactly.
class VariationsDialog : public QDialog {
    Q_OBJECT

public:
    VariationsDialog(PictureView* view, ImageView* canvas, QWidget* parent = nullptr,
                     const QList<double>& initial = QList<double>());
    ~VariationsDialog() override;

    QList<double> valuesForTest() const;
    QImage originalThumbnailForTest() const { return originalImage_; }

    void accept() override;
    void reject() override;

private:
    struct BandState {
        double color[3] = {0.0, 0.0, 0.0};
        double lightness = 0.0;
    };

    void buildUi();
    void clickColor(int direction);
    void clickLower(int which);
    void applyChange();
    void applyPreview();
    void cancelPreview();
    void refreshThumbnails();
    QList<double> values() const;
    QList<double> zeroValues() const;
    QList<double> stepValues(int colorDirection, int lowerWhich) const;
    int activeBand() const;
    bool saturationMode() const;
    void updateModeUi();
    bool hasOriginalDocument() const;
    bool hasActiveOrigin() const;

    QPointer<PictureView> view_;
    quint64 documentGeneration_ = 0;
    ImageView* canvas_ = nullptr;
    BandState bands_[3];
    double saturation_ = 0.0;
    bool previewing_ = false;
    QImage originalImage_;

    QToolButton* originalButton_ = nullptr;
    QToolButton* currentButton_ = nullptr;
    QToolButton* colorButtons_[6] = {};
    QToolButton* lighterButton_ = nullptr;
    QToolButton* darkerButton_ = nullptr;
    QRadioButton* shadowsButton_ = nullptr;
    QRadioButton* midtonesButton_ = nullptr;
    QRadioButton* highlightsButton_ = nullptr;
    QRadioButton* saturationButton_ = nullptr;
    QSlider* fineCoarse_ = nullptr;
    QCheckBox* showClipping_ = nullptr;
    QCheckBox* preview_ = nullptr;
};

} // namespace pictura
