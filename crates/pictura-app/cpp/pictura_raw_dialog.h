#pragma once

#include <QtCore/QList>
#include <QtCore/QString>
#include <QtWidgets/QDialog>

#include "acr/acr_panels.h"
#include "acr/acr_settings.h"
#include "acr/acr_tool_state.h"

#include <QtCore/QRect>
#include <QtCore/QSize>
#include <functional>
#include <optional>

class QLabel;
class QPushButton;
class QStackedWidget;
class QTabBar;
class QTimer;

namespace pictura {

class AcrHistogram;
class AcrPanel;
class AcrPreviewPane;
class AcrToolOptions;
class AcrToneCurvePanel;
class AcrToolbar;
class PictureView;
enum class RawSettingsAction;

// `Filter > Pictura Raw…`: the tabbed ACR dialog — a preview pane, a histogram,
// an icon tab strip of the eleven panels, a photo-information status bar, and
// OK / Cancel, over the shared settings map carried as text. The header names
// the document filename and active layer.
class PicturaRawDialog : public QDialog {
    Q_OBJECT

public:
    PicturaRawDialog(PictureView* view, const QString& path, const QString& initialSettings,
                     QWidget* parent = nullptr, const QString& documentName = {},
                     const QString& layerName = {});
    // A camera raw open (#400): previews `view`'s pending raw source, with an
    // absolute white balance that resets to `asShot`.
    enum class RawOpenUse { OpenDocument, ProcessorSettings, SmartObject };
    PicturaRawDialog(PictureView* view, const AcrAsShot& asShot, const QString& initialSettings,
                     QWidget* parent = nullptr, const QString& documentName = {},
                     const QString& layerName = {}, RawOpenUse use = RawOpenUse::OpenDocument);

    // The full settings text with the edited values written back.
    QString settingsText() const;

    // A raw open's Done (#401): save the settings, open nothing. The dialog
    // is rejected with this set.
    bool takeSaveOnlyRequest();
    bool embedSettings();

    // Whether Shift was held on a raw open's OK, which reads "Open Object"
    // while Shift is down: open the file as a Smart Object (#1466).
    bool openAsObject() const { return openAsObject_; }

    // How a raw open's Save Image (#402) runs its nested dialogs (Save
    // Options, the replace question): true when accepted. The coordinator
    // routes them through its import-dialog runner.
    void setDialogRunner(std::function<bool(QDialog&)> runner) { runner_ = std::move(runner); }

    // Run the dialog modally; on OK fill `out` with the edited settings text.
    static bool get(QWidget* parent, PictureView* view, const QString& path,
                    const QString& initialSettings, QString* out,
                    const QString& documentName = {}, const QString& layerName = {});

    // The requested initial size for a host window inside `available`: about
    // 90% of the host height, a proportional width, clamped to the screen.
    static QSize initialSizeFor(const QSize& hostSize, const QRect& available);

    QTabBar* tabBarForTest() const { return tabs_; }
    AcrPreviewPane* previewPaneForTest() const { return preview_; }
    AcrHistogram* histogramForTest() const { return histogram_; }
    AcrToolbar* toolbarForTest() const { return toolbar_; }

    void accept() override;

protected:
    bool eventFilter(QObject* watched, QEvent* event) override;

private:
    PicturaRawDialog(PictureView* view, const QString& path, std::optional<AcrAsShot> asShot,
                     const QString& initialSettings, QWidget* parent,
                     const QString& documentName, const QString& layerName, RawOpenUse use);

    void buildControlPanels();
    void buildToolbar();
    void applyInitialGeometry();
    void updateWindowTitle();
    void updatePhotoInfo();
    void syncPanels();
    void applyWhiteBalanceSample(int r, int g, int b);
    void commitToolState(bool captureBefore = false);
    void nudgeInt(const QByteArray& key, double delta);
    void nudgeDouble(const QByteArray& key, double delta);
    void applyTargetedDrag(double dx, double dy, int r, int g, int b);
    void refresh();
    void render();
    void saveImage();
    bool updateSettingsFile(RawSettingsAction action);

    PictureView* view_ = nullptr;
    QString path_;
    QString documentName_;
    QString layerName_;
    AcrSettings settings_;
    std::optional<AcrAsShot> asShot_;
    QTabBar* tabs_ = nullptr;
    QStackedWidget* stack_ = nullptr;
    AcrPreviewPane* preview_ = nullptr;
    AcrHistogram* histogram_ = nullptr;
    AcrToolbar* toolbar_ = nullptr;
    AcrToolOptions* toolOptions_ = nullptr;
    QList<AcrPanel*> controlPanels_;
    AcrToneCurvePanel* toneCurve_ = nullptr;
    QTimer* refreshTimer_ = nullptr;
    QLabel* toolHint_ = nullptr;
    QLabel* saveStatus_ = nullptr;
    // A raw open's OK button; null in every other use.
    QPushButton* openButton_ = nullptr;
    QString openLabel_;
    QLabel* photoName_ = nullptr;
    QLabel* photoInfo_ = nullptr;
    QLabel* opcodeWarning_ = nullptr;
    AcrToolState toolState_;
    std::function<bool(QDialog&)> runner_;
    bool beforeCaptured_ = false;
    bool renderPending_ = false;
    bool saveOnly_ = false;
    bool openAsObject_ = false;
};

// Apply `settings` to `path` as a document job (#1204) with the progress
// window: true when it landed one "Pictura Raw" state, false when refused or
// cancelled, leaving the document and history unchanged.
bool applyPicturaRaw(QWidget* parent, PictureView& view, const QString& path,
                     const QString& settings);

// Delete smart filter `index` on `path`, or clear them all when it is negative.
// Removing the filter that develops an embedded raw file runs as a document job
// with the progress window. True when one history state landed.
bool removeSmartFilters(QWidget* parent, PictureView& view, const QString& path, int index);

} // namespace pictura
