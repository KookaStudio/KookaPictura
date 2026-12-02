#pragma once

#include <QtCore/QList>
#include <QtCore/QString>
#include <QtWidgets/QDialog>

#include "acr/acr_panels.h"
#include "acr/acr_settings.h"

#include <functional>
#include <optional>

class QLabel;
class QStackedWidget;
class QTabBar;
class QTimer;

namespace pictura {

class AcrHistogram;
class AcrPanel;
class AcrPreviewPane;
class AcrToneCurvePanel;
class PictureView;
enum class RawSettingsAction;

// `Filter > Pictura Raw…`: the tabbed ACR dialog — a preview pane, a histogram,
// an icon tab strip of the eight panels, a photo-information status bar, and
// OK / Cancel, over the shared settings map carried as text.
class PicturaRawDialog : public QDialog {
    Q_OBJECT

public:
    PicturaRawDialog(PictureView* view, const QString& path, const QString& initialSettings,
                     QWidget* parent = nullptr);
    // A camera raw open (#400): previews `view`'s pending raw source, with an
    // absolute white balance that resets to `asShot`.
    PicturaRawDialog(PictureView* view, const AcrAsShot& asShot, const QString& initialSettings,
                     QWidget* parent = nullptr);

    // The full settings text with the edited values written back.
    QString settingsText() const;

    // A raw open's Done (#401): save the settings, open nothing. The dialog
    // is rejected with this set.
    bool takeSaveOnlyRequest();
    bool embedSettings();

    // How a raw open's Save Image (#402) runs its nested dialogs (Save
    // Options, the replace question): true when accepted. The coordinator
    // routes them through its import-dialog runner.
    void setDialogRunner(std::function<bool(QDialog&)> runner) { runner_ = std::move(runner); }

    // Run the dialog modally; on OK fill `out` with the edited settings text.
    static bool get(QWidget* parent, PictureView* view, const QString& path,
                    const QString& initialSettings, QString* out);

    QTabBar* tabBarForTest() const { return tabs_; }
    AcrPreviewPane* previewPaneForTest() const { return preview_; }
    AcrHistogram* histogramForTest() const { return histogram_; }

private:
    PicturaRawDialog(PictureView* view, const QString& path, std::optional<AcrAsShot> asShot,
                     const QString& initialSettings, QWidget* parent);

    void buildControlPanels();
    void updatePhotoInfo();
    void refresh();
    void render();
    void saveImage();
    bool updateSettingsFile(RawSettingsAction action);

    PictureView* view_ = nullptr;
    QString path_;
    AcrSettings settings_;
    std::optional<AcrAsShot> asShot_;
    QTabBar* tabs_ = nullptr;
    QStackedWidget* stack_ = nullptr;
    AcrPreviewPane* preview_ = nullptr;
    AcrHistogram* histogram_ = nullptr;
    QList<AcrPanel*> controlPanels_;
    AcrToneCurvePanel* toneCurve_ = nullptr;
    QTimer* refreshTimer_ = nullptr;
    QLabel* saveStatus_ = nullptr;
    QLabel* photoName_ = nullptr;
    QLabel* photoInfo_ = nullptr;
    QLabel* opcodeWarning_ = nullptr;
    std::function<bool(QDialog&)> runner_;
    bool renderPending_ = false;
    bool saveOnly_ = false;
};

// Apply `settings` to `path` as a document job (#1204) with the progress
// window: true when it landed one "Pictura Raw" state, false when refused or
// cancelled, leaving the document and history unchanged.
bool applyPicturaRaw(QWidget* parent, PictureView& view, const QString& path,
                     const QString& settings);

} // namespace pictura
