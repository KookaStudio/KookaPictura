#pragma once

#include <QtCore/QPointer>
#include <QtCore/QList>
#include <QtCore/QTimer>
#include <QtCore/QString>
#include <QtGui/QImage>
#include <QtWidgets/QDialog>

class QCheckBox;
class QComboBox;
class QIODevice;
class QLabel;
class QSlider;
class QSpinBox;

namespace pictura {

class ImageView;
class PictureView;

// Image > Adjustments > Match Color (#352): match the active layer's colours
// to a source document, one of its layers, or the loaded statistics, with a
// Lab mean/std transfer. The modeless dialog keeps its
// statistics independent of the canvas preview. Sliders
// preview live, and OK commits exactly one "Match Color" state. Adobe's
// kernel is closed; the transfer is the approximation pinned in the
// add-match-color OpenSpec change.
class MatchColorDialog : public QDialog {
    Q_OBJECT

public:
    // One candidate source document, by tab title. The combo's "None" entry
    // (the target itself) is implicit; `sources` holds only real documents.
    struct Source {
        QString name;
        QPointer<PictureView> view;
        quint64 generation = 0;
    };

    MatchColorDialog(PictureView* view, ImageView* canvas, const QList<Source>& sources,
                     QWidget* parent = nullptr);

    // Read/write the six source statistics doubles (mean then std, Lab) as
    // the in-tree `.sta` payload: the ASCII magic `PCTMCST`, a version byte,
    // then six little-endian f64s. Adobe's own format is undocumented, so a
    // lossless Save->Load round trip is the contract. The device must be
    // open; public for the Qt Test.
    static QList<double> readStatistics(QIODevice* device);
    static bool writeStatistics(QIODevice* device, const QList<double>& statistics);

    ~MatchColorDialog() override;
    void documentClosing(PictureView* view);
    void accept() override;
    void reject() override;

signals:
    void previewChanged(const QImage& image, const QRect& area);

private:
    bool eventFilter(QObject* watched, QEvent* event) override;
    void buildUi();
    void rebuildLayerCombo();
    void updateThumbnail();
    void recomputeStats();
    void applyPreview();
    void cancelPreview();
    void saveStatistics();
    void loadStatistics();

    bool hasOriginalDocument() const;
    bool hasActiveOrigin() const;
    bool hasValidSource() const;
    QPointer<PictureView> view_;
    quint64 documentGeneration_ = 0;
    QPointer<ImageView> canvas_;
    QString targetPath_;
    QTimer previewTimer_;
    bool finished_ = false;
    QList<Source> sources_;

    QComboBox* sourceCombo_ = nullptr;
    QComboBox* layerCombo_ = nullptr;
    QLabel* layerLabel_ = nullptr;
    QLabel* thumbnail_ = nullptr;
    QString targetLayer_;
    QImage targetImage_;
    QList<double> loadedStats_;
    QCheckBox* useSourceSelection_ = nullptr;
    QCheckBox* useTargetSelection_ = nullptr;
    QCheckBox* ignoreSelection_ = nullptr;
    QCheckBox* neutralize_ = nullptr;
    QSlider* luminanceSlider_ = nullptr;
    QSpinBox* luminanceSpin_ = nullptr;
    QSlider* intensitySlider_ = nullptr;
    QSpinBox* intensitySpin_ = nullptr;
    QSlider* fadeSlider_ = nullptr;
    QSpinBox* fadeSpin_ = nullptr;
    QCheckBox* preview_ = nullptr;
    QList<double> targetStats_;
    QList<double> sourceStats_;
    bool previewing_ = false;
    bool updatingPreview_ = false;
};

} // namespace pictura
