#pragma once

#include <QtCore/QByteArray>
#include <QtCore/QList>
#include <QtCore/QPointer>
#include <QtCore/QPair>
#include <QtCore/QPointer>
#include <QtCore/QPoint>
#include <QtCore/QRect>
#include <QtCore/QSize>
#include <QtCore/QString>
#include <QtGui/QImage>
#include <QtGui/QColor>
#include <QtWidgets/QDialog>

#include "filter_commands.h"

class QComboBox;
class QListWidget;
class QListWidgetItem;
class QScrollArea;
class QShowEvent;
class QTimer;
class QToolButton;
class QVBoxLayout;
class QWidget;

namespace pictura {

class FilterParamControls;
class GalleryPreviewCanvas;
class PictureView;

// CS6's Filter Gallery (docs/06-filters/artistic-filters.md, FILT-080): a
// large preview, the gallery filters as thumbnails by category, the selected
// effect's options, and a stack of effect layers. Effects stack like layers —
// the bottom row is applied first — and each can be hidden with its eye,
// dragged to reorder, or deleted. The stack previews in the dialog's pane on a
// reduced copy of the visible picture, leaving the document alone; OK filters
// the layer at full resolution as one "Filter Gallery" history state.
class FilterGalleryDialog : public QDialog {
    Q_OBJECT

public:
    struct Effect {
        QString kind;
        QList<double> values;
        bool visible = true;
    };

    using Category = QPair<QString, QList<const FilterCommandSpec*>>;

    enum class CommitResult { Applied, NothingVisible, Refused };

    explicit FilterGalleryDialog(PictureView* view, QWidget* parent = nullptr,
                                 const QColor& background = Qt::white);
    ~FilterGalleryDialog() override;
    bool thumbnailReadyForTest() const { return !thumbnailSample_.isNull(); }
    void queueThumbnailForTest();

    // The gallery's filters by category, in CS6 order. A gallery filter with no
    // engine kernel yet is left out.
    static QList<Category> categories();

    // The picture as a thumbnail sees it: scaled to cover the thumbnail size
    // and cropped to its centre, in RGBA8888.
    static QImage thumbnailSample(const QImage& picture);

    // The stack, first-applied first.
    QList<Effect> effects() const { return effects_; }

    // Replace the stack (first-applied first) and select the top effect, as
    // re-editing a Filter Gallery Smart Filter opens on its stored stack.
    void setEffects(const QList<Effect>& effects);

    // Index into effects() of the effect whose options are shown.
    int selectedEffect() const { return selected_; }

    // What clicking a thumbnail does: the selected effect becomes `kind`, on
    // its defaults.
    void selectFilter(const QString& kind);

    // New effect layer: a copy of the selected effect, above it.
    void addEffect();

    // Delete the selected effect; the last one cannot be deleted.
    void deleteEffect();

    // Show or hide the effect at `index` (the eye).
    void setEffectVisible(int index, bool visible);

    // Commit the visible effects as one history state. With every effect
    // hidden nothing is committed, which is not a refusal.
    CommitResult commit();

    // The cached filtered copy the pane draws: the visible part of the picture
    // plus its filter-context and pan margins, reduced and filtered.
    QImage previewImage() const;

    // A display-only crop and the pane's status when a candidate is unavailable.
    QImage bakedPreviewImage() const;
    QString previewStatus() const;

    // The document rect drawn in the Gallery pane.
    QRect previewRegion() const { return previewRegion_; }

protected:
    void showEvent(QShowEvent* event) override;
    bool eventFilter(QObject* watched, QEvent* event) override;

private:
    QWidget* buildThumbnails();
    QWidget* buildPreview();
    void selectEffect(int index);
    void rebuildList();
    void showVisibility(QListWidgetItem* item, bool visible);
    void effectMoved(int from, int to);
    void schedulePreview();
    void previewScrolled();
    void runPreview();
    void pollPreview();
    void showUnavailablePreview();
    void stopPreviewWork();
    void visibleStack(QStringList* kinds, QList<double>* params) const;
    void pollSample();
    void pollThumbnail();
    void layoutPreview();
    QSize documentSize() const;
    QRect visibleRegion() const;
    QRect neededRegion() const;
    QRect paddedRegion() const;
    bool previewCoversNeeded() const;
    double previewScale() const;
    void setZoom(double zoom);
    void setZoomAt(double zoom, const QPointF& anchor);
    void stepZoom(bool zoomIn, const QPointF& anchor);
    QPointF previewCentre() const;
    QPointF documentPointAt(const QPointF& viewportPoint) const;
    double fitZoom() const;
    void previewSourceChanged();
    void scheduleThumbnail();
    void startSample();
    void useSample(QImage seed);
    void renderNextThumbnail();

    bool hasOriginalDocument() const;
    QPointer<PictureView> view_;
    quint64 documentGeneration_ = 0;
    QColor paperColor_;
    QList<Effect> effects_;
    int selected_ = 0;
    double zoom_ = 1.0;
    bool panning_ = false;
    QPoint panAnchor_;
    QPoint panStart_;

    QScrollArea* previewArea_ = nullptr;
    GalleryPreviewCanvas* previewCanvas_ = nullptr;
    QRect previewRegion_;
    double previewScale_ = 0.0;
    bool previewDirty_ = false;
    bool committing_ = false;
    bool previewWaitingForDisplay_ = false;
    bool settledDuringPreview_ = false;
    QComboBox* zoomCombo_ = nullptr;
    QWidget* thumbnailPane_ = nullptr;
    QList<QToolButton*> thumbnails_;
    QComboBox* filterCombo_ = nullptr;
    QVBoxLayout* optionsLayout_ = nullptr;
    QWidget* options_ = nullptr;
    FilterParamControls* controls_ = nullptr;
    QListWidget* list_ = nullptr;
    QTimer* previewTimer_ = nullptr;
    QTimer* previewPollTimer_ = nullptr;
    QTimer* samplePollTimer_ = nullptr;
    QTimer* thumbnailPollTimer_ = nullptr;
    QRect pendingPreviewRegion_;
    double pendingPreviewScale_ = 0.0;
    QTimer* thumbnailTimer_ = nullptr;
    bool finished_ = false;
    bool thumbnailDelayedRetry_ = false;
    QImage thumbnailSample_;
    QByteArray thumbnailRgba_;
    double thumbnailScale_ = 1.0;
    QRect thumbnailCenter_;
    int nextThumbnail_ = 0;
};

} // namespace pictura
