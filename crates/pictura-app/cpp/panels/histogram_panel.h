#pragma once

#include "histogram_stats_block.h"
#include "histogram_view.h"

#include <QtCore/QPointer>
#include <QtCore/QString>
#include <QtCore/QStringList>
#include <QtCore/QVector>
#include <QtGui/QColor>
#include <QtWidgets/QWidget>

class QComboBox;
class QMenu;
class QTimer;
class QToolButton;

namespace pictura {

class PictureView;

// Window > Histogram (#515): Compact, Expanded, and All Channels views over
// bins the document bridge computes on a worker. The channel, source, and
// display toggles are panel state, never document data.
class HistogramPanel : public QWidget {
    Q_OBJECT

public:
    enum class ViewMode { Compact, Expanded, AllChannels };
    // Channel menu codes beside plane indices (red 0 … luminosity 3, extras 4+).
    static constexpr int RgbComposite = -1;
    static constexpr int Colors = -2;

    explicit HistogramPanel(QWidget* parent = nullptr);
    ~HistogramPanel() override;

    void setView(PictureView* view);
    // A cached read, as every document change triggers.
    void refresh();
    void uncachedRefresh();
    // The active layer changed without a document change: re-read only when
    // the source follows the active layer.
    void activeLayerChanged();
    void updatePanelMenu(QMenu* menu);

    void setViewMode(ViewMode mode);
    ViewMode viewMode() const { return mode_; }
    void setShowStatistics(bool show);
    void setShowChannelsInColor(bool show);

    // Back to a fresh panel's view, toggles, channel, and source.
    void resetForTest();

    int channelIndexForTest() const;
    QString channelLabelForTest() const;
    QStringList channelLabelsForTest() const;
    void setChannelIndexForTest(int index);
    int seriesCountForTest() const;
    QVector<QColor> seriesColorsForTest() const;
    int channelPlotCountForTest() const;
    QColor channelPlotColorForTest(int plot) const;
    quint32 channelPlotBinForTest(int plot, int level) const;
    quint32 topBinForTest(int level) const;
    // Display-level count of `plane` (red 0 … luminosity 3, extras 4+).
    quint64 binForTest(int plane, int level) const;
    quint64 originalBinForTest(int plane, int level) const;
    bool previewActiveForTest() const { return hasPreview(); }
    bool controlsVisibleForTest() const;
    bool sourceVisibleForTest() const;
    bool statisticsVisibleForTest() const;
    bool warningVisibleForTest() const;
    int sourceIndexForTest() const;
    void setSourceIndexForTest(int index);
    bool sourceEnabledForTest(int index) const;
    QString statForTest(HistogramStatsBlock::Field field) const;
    int cacheLevelForTest() const { return cacheLevel_; }
    quint64 pixelsForTest() const { return pixels_; }
    int levelsForTest() const { return levels_; }
    HistogramView* histogramForTest() const { return histogram_; }
    QToolButton* refreshButtonForTest() const { return refreshButton_; }
    QToolButton* warningButtonForTest() const { return warningButton_; }
    // Spin the event loop until the pending read lands; false on timeout.
    bool waitForTest(int timeoutMs = 10000);

protected:
    bool eventFilter(QObject* watched, QEvent* event) override;

private:
    void start(bool uncached);
    // The Source menu index a read uses: Entire Image while the menu is hidden.
    int effectiveSource() const;
    void poll();
    void land(const QVector<quint64>& data);
    void clearData();
    void rebuildChannels();
    void updateSource();
    void layoutForView();
    void applyChannel();
    void updateStats();
    void placeWarning();
    int channelCode() const;
    bool grayscale() const;
    bool cmyk() const;
    bool lab() const;
    int colorPlaneCount() const;
    int compositePlaneCount() const;
    QVector<quint32> display(const QVector<quint64>& bins) const;
    QVector<quint64> composite() const;
    QVector<quint64> originalComposite() const;
    bool hasPreview() const;
    QColor channelHue(int plane) const;
    QColor planeColor(int plane) const;

    QPointer<PictureView> view_;
    ViewMode mode_ = ViewMode::Compact;
    bool showStats_ = true;
    bool showColor_ = false;
    QString documentMode_;
    QStringList extraNames_;

    QWidget* controls_ = nullptr;
    QComboBox* channel_ = nullptr;
    QWidget* sourceRow_ = nullptr;
    QComboBox* source_ = nullptr;
    QToolButton* refreshButton_ = nullptr;
    QToolButton* warningButton_ = nullptr;
    HistogramView* histogram_ = nullptr;
    QWidget* channelHost_ = nullptr;
    QVector<HistogramView*> channelPlots_;
    HistogramStatsBlock* stats_ = nullptr;
    QTimer* poll_ = nullptr;

    quint64 ticket_ = 0;
    int levels_ = 0;
    quint64 pixels_ = 0;
    int cacheLevel_ = 0;
    QVector<QVector<quint64>> planes_;
    QVector<QVector<quint64>> originalPlanes_;
    bool previewActive_ = false;
    int first_ = -1;
    int last_ = -1;
};

} // namespace pictura
