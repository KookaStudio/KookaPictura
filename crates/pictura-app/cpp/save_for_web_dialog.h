#pragma once

#include <QtCore/QByteArray>
#include <QtCore/QFutureWatcher>
#include <QtCore/QString>
#include <QtCore/QVector>
#include <QtGui/QImage>
#include <QtWidgets/QDialog>

#include "save_for_web_settings.h"
#include "web_output_settings.h"

#include <QtCore/QHash>
#include <QtCore/QList>
#include <QtCore/QRect>

#include <functional>

class QCheckBox;
class QComboBox;
class QLabel;
class QListWidget;
class QVBoxLayout;
class QPushButton;
class QSpinBox;
class QStackedWidget;
class QTabBar;
class QTimer;

namespace pictura {

class ColorTableWidget;
class PictureView;
class WebPreviewPane;

// File > Save for Web opens the web-optimisation dialog. Original /
// Optimized / 2-Up / 4-Up previews, per-pane settings, the colour-table editor
// for GIF/PNG-8, a dialog-level Metadata menu, and Image Size. Save writes the
// active pane's optimised bytes; for a sliced document it opens Save Optimized
// As and writes the slice images plus HTML/CSS. Done keeps the active pane's
// settings and the Metadata choice for the next opening.
class SaveForWebDialog : public QDialog {
    Q_OBJECT

public:
    enum Format { Gif, Jpeg, Png8, Png24, Wbmp };

    explicit SaveForWebDialog(const QImage& image, QWidget* parent = nullptr);
    SaveForWebDialog(const QImage& image, WebMetadata metadata,
                     QWidget* parent = nullptr);
    ~SaveForWebDialog() override;

    // The active pane's optimised file for the current settings, and its suffix.
    QByteArray encoded() const;
    QString suffix() const;
    bool historyLogOmitted() const;
    // The image Image Size makes, before optimisation.
    QImage sized() const;
    // Write `encoded()` to `path`; false on a write failure.
    bool saveTo(const QString& path) const;
    // Write the slice images and/or HTML for the active pane's settings.
    bool writeSlices(const QString& path, int format, int layout,
                     const QVector<SlicePlacement>& cells, const QString& title) const;

    void setExportSlices(QVector<ExportSlice> slices);
    bool hasSelectedSlices() const;
    bool exportSlices(const QString& path, int format, bool selectedOnly,
                      const QString& title) const;
    const WebOutputSettings& outputSettings() const { return outputSettings_; }
    void setOutputSettings(const WebOutputSettings& settings) { outputSettings_ = settings; }

    // Build scaled, named export cells from the document's resolved slices.
    static QVector<SlicePlacement> buildSliceCells(const QVector<ExportSlice>& slices,
                                                   const QSize& documentSize,
                                                   const QSize& targetSize,
                                                   const QString& base,
                                                   const QString& suffix);

    // Test and flow hooks.
    int activePaneForTest() const { return activePane_; }
    WebSettings paneSettingsForTest(int pane) const;
    void setActivePaneForTest(int pane) { setActivePane(pane); }
    void repopulateForTest() { repopulate(); }
    QVector<QRgb> colorTableForTest() const;
    void editSwatchForTest(int index, const QColor& color);
    void deleteSwatchForTest(int index);
    void mapSwatchForTest(int index, bool transparent);
    void sortSwatchesForTest(int sort);
    void addSwatchForTest(const QColor& color);
    bool saveColorTableForTest(const QString& path) const;
    bool loadColorTableForTest(const QString& path);

protected:
    bool eventFilter(QObject* watched, QEvent* event) override;

private:
    void buildUi();
    void applyPreset(int index);
    void refresh();
    void remember() const;
    void restore();
    void applySettingsToWidgets(const WebSettings& settings);
    void setActivePane(int pane);
    void repopulate();
    QByteArray encodedForPane(int pane) const;
    struct PreviewKey {
        QSize outputSize;
        QRect bounds;
        QByteArray options;
        int interpolation;
        int metadataLevel;
        bool operator==(const PreviewKey& other) const;
    };
    struct PreviewInput {
        PreviewKey key;
        WebSettings settings;
    };
    struct PreviewResult {
        PreviewKey key;
        QImage image;
        QVector<QRgb> palette;
        qsizetype bytes = 0;
    };
    void buildPreviewPanes(QVBoxLayout* layout);
    void setupPreviewJob();
    void refreshPreview();
    void startPreviewJob();
    PreviewInput previewInput(int pane) const;
    const PreviewResult* cachedPreview(const PreviewKey& key) const;
    void storePreview(PreviewResult result);
    void selectPreviewSlice(const QPoint& pos, Qt::KeyboardModifiers modifiers);
    static PreviewResult renderPreview(const QImage& image, const WebMetadata& metadata,
                                       const PreviewInput& input);
    void onColorEdited(int index, QRgb color);
    void editPalettes(const std::function<bool(QByteArray&, WebSettings&, QSize)>& edit);
    void onAddColor(QRgb color);
    void onDeleteColor(int index);
    void onSortColors(int sort);
    void onTransparency(int index, bool transparent);
    void onLoadColorTable();
    void onSaveColorTable();
    void storeMetadataLevel();
    void buildSliceControls(QVBoxLayout* layout);
    QList<int> selectedRows() const;
    QList<int> selectedKeys() const;
    int selectedKey() const;
    int settingsKey(int key) const;
    const WebSettings& effectiveSettings(int pane, int key) const;
    const WebSettings& currentSettings(int pane) const;
    void editSelectedSettings(
        int pane, const std::function<void(WebSettings&, const ExportSlice*)>& edit);
    void copySettingsToSelection(int pane, const WebSettings& settings);
    void linkSelectedSlices();
    void unlinkSlices(bool all);
    QRect scaledSlice(const ExportSlice& slice, const QSize& target) const;
    QImage optimizationImage() const;
    WebSettings previewSettings(int pane) const;
    QRect optimizationBounds(const QSize& size) const;
    bool writeSliceOutput(const QString& path, int format, const QVector<SlicePlacement>& cells,
                          const QString& title, const WebOutputSettings& output) const;
    QString formatName(int format) const;

    QImage original_;
    WebMetadata rawMetadata_;
    WebSettings panes_[4];
    QHash<int, WebSettings> slicePanes_[4];
    QVector<ExportSlice> exportSlices_;
    QHash<int, int> linked_;
    int nextLinkKey_ = -2;
    WebOutputSettings outputSettings_ = currentWebOutputSettings();
    QListWidget* sliceList_ = nullptr;
    QWidget* sliceControls_ = nullptr;
    QPushButton* link_ = nullptr;
    QPushButton* unlink_ = nullptr;
    QPushButton* unlinkAll_ = nullptr;
    int activePane_ = 1;
    int metadataLevel_ = 0;

    QTabBar* tabs_ = nullptr;
    QVector<WebPreviewPane*> views_;
    QFutureWatcher<QList<PreviewResult>>* previewJob_ = nullptr;
    QTimer* previewTimer_ = nullptr;
    QList<PreviewKey> runningPreviews_;
    QList<PreviewResult> previewCache_;
    QList<PreviewInput> missingPreviews_;
    quint64 nextPaletteRevision_ = 0;
    QVector<QLabel*> infos_;
    QComboBox* preset_ = nullptr;
    QComboBox* format_ = nullptr;
    QStackedWidget* settings_ = nullptr;
    // GIF / PNG-8
    QComboBox* reduction_ = nullptr;
    QSpinBox* colors_ = nullptr;
    QComboBox* dither_ = nullptr;
    QSpinBox* ditherAmount_ = nullptr;
    QSpinBox* webSnap_ = nullptr;
    QCheckBox* transparency_ = nullptr;
    QCheckBox* interlaced_ = nullptr;
    QComboBox* matte_ = nullptr;
    // JPEG
    QComboBox* qualityPreset_ = nullptr;
    QSpinBox* quality_ = nullptr;
    QCheckBox* progressive_ = nullptr;
    QCheckBox* optimized_ = nullptr;
    // PNG-24
    QCheckBox* pngTransparency_ = nullptr;
    // WBMP
    QComboBox* wbmpDither_ = nullptr;
    QSpinBox* wbmpAmount_ = nullptr;
    // Image Size
    QSpinBox* width_ = nullptr;
    QSpinBox* height_ = nullptr;
    QSpinBox* percent_ = nullptr;
    QCheckBox* constrain_ = nullptr;
    QComboBox* resample_ = nullptr;
    // Metadata and colour table
    QComboBox* metadata_ = nullptr;
    ColorTableWidget* colorTable_ = nullptr;
    QPushButton* repopulate_ = nullptr;
};

// Run the dialog on `view`'s flattened image and, on Save, write the optimised
// file, or the slice export when the document has user slices. False when
// cancelled, without a document, or on a write failure.
bool saveForWebFromView(QWidget* parent, PictureView* view, const QString& documentName,
                        QString* notice = nullptr);

} // namespace pictura
