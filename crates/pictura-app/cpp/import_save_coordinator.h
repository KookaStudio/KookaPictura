#pragma once

#include <QtCore/QElapsedTimer>
#include <QtCore/QHash>
#include <QtCore/QJsonObject>
#include <QtCore/QObject>
#include <QtCore/QPointer>
#include <QtCore/QSet>
#include <QtCore/QString>
#include <QtCore/QStringList>
#include <QtGui/QColor>

#include <functional>
#include <memory>
#include <optional>

#include "document_window.h"
#include "recovery_store.h"
#include "save_format_options.h"

class QDialog;
class QTemporaryDir;
class QTimer;
class QWidget;

namespace pictura {

struct Preferences;

class DocumentAutoUpdate;
class DocumentRegistry;
class PictureView;
class IndexedColorDialog;
struct SessionState;

// Owns the file seam: the async open pipeline and its tokens/probes, the
// save/save-as/revert and PDF/EPS/Open As import paths, the recent list,
// save-format options, smart-object edit sessions, and crash recovery. The
// frame keeps the chrome and forwards its entry points here.
class ImportSaveCoordinator : public QObject {
    Q_OBJECT

public:
    struct Hooks {
        // Frame-owned view setup; open and recovered views get it before they
        // are handed to the registry.
        std::function<void(PictureView*)> applyColorSettings;
        std::function<bool()> gpuCompute;
        std::function<void()> requestRefresh;
        std::function<void()> updateWindowTitle;
        std::function<void(PictureView*)> openCommitted;
        std::function<void(const QString& message, int timeoutMs)> showStatus;
        std::function<void(const QString& commandId, const QJsonObject& values)> recordCommand;
        std::function<quint64(const QString& commandId, const QJsonObject& values)> reserveRecording;
        std::function<void(quint64 token, bool saved)> finishRecording;
        std::function<void()> updateSaveProgress;
        // Persist the whole session when available; without it the coordinator
        // rewrites only its own slice of the stored state.
        std::function<void()> saveSession;
        std::function<QColor()> foregroundColor;
        std::function<QColor()> backgroundColor;
        // Commit an open type session on `view` before a close checks for
        // unsaved changes, so the prompt covers the text.
        std::function<void(PictureView*)> commitTextEdit;
        // Whether a tool holds unfinished work on `view`: text being typed, a
        // pending transform or a drag.
        std::function<bool(PictureView*)> toolBusy;
    };

    ImportSaveCoordinator(DocumentRegistry& documents, QWidget* dialogParent,
                          Hooks hooks = {}, QObject* parent = nullptr);
    ~ImportSaveCoordinator() override;

    // The session slice this collaborator owns.
    void saveState(SessionState& state, Preferences& prefs) const;
    void loadState(const SessionState& state, const Preferences& prefs);

    // Open entry points. A started open returns its token; completion arrives
    // on documentOpenFinished.
    quint64 startOpenPath(const QString& path, bool reportFailure = true);
    quint64 startOpenImagePath(const QString& path);
    quint64 startOpenAsSmartObjectPath(const QString& path);
    quint64 startOpenDocumentAtPath(const QString& path, bool interactive = true,
                                    bool reportFailure = false);
    bool openPath(const QString& path);
    bool openImagePath(const QString& path);
    bool openDocumentAtPath(const QString& path, bool interactive = true);
    // A user-initiated open (File > Open, Open Recent): a successful open is
    // recorded as an Open action step.
    quint64 startUserOpen(const QString& path, bool reportFailure = false);
    // Batch's Suppress Color Profile Warnings: keep the embedded profile
    // without the mismatch/missing prompt while set.
    void setSuppressProfileWarnings(bool suppress) { suppressProfileWarnings_ = suppress; }
    OpenOutcome openDocumentAtPathOutcome(const QString& path, bool interactive = true,
                                          bool* memoryRefused = nullptr);
    bool openAsSmartObjectPath(const QString& path);
    bool confirmProfileForOpen(PictureView* view, const QString& path);
    void wireOpenSignals(PictureView* view);
    void setOpenDelayForTest(int ms) { openDelayForTest_ = ms; }
    int openDelayForTest() const { return openDelayForTest_; }
    void setNextNativeOpenPanicForTest() { nextNativeOpenPanicForTest_ = true; }
    void waitForOpensForTest();
    void cancelAllOpens();
    void cancelOpenForView(PictureView* view);

    static bool isNativeDocumentPath(const QString& path);
    static bool saveRunsOnWorker(const QString& path);
    static bool isPdfPath(const QString& path);

    // Save / close.
    bool saveActive(bool interactive = true, bool backgroundAllowed = false);
    bool saveActiveAs(const QString& path, bool backgroundAllowed = false,
                      std::optional<bool> includeMerged = std::nullopt, int formatId = -1,
                      const SaveFormatOptions* jpeg2000 = nullptr,
                      std::optional<bool> jpeg2000Embed = std::nullopt);
    // Save a known path with the remembered options for its suffix (no dialog):
    // the path used by the control server and recorded-command replay. A
    // recorded Save As step's `stepOptions` overlay the remembered options for
    // this save without being remembered.
    bool saveActiveAtPath(const QString& path, const QJsonObject& stepOptions = {});
    bool saveAsWithDialog(bool backgroundAllowed = false, int preferredFilter = -1,
                          const QJsonObject& stepOptions = {});
    // Open the Save As dialog with the Photoshop PDF filter selected and seed
    // the Save Adobe PDF dialog with `stepOptions` (a default action's step).
    bool saveAsPhotoshopPdfWithDialog(const QJsonObject& stepOptions = {});
    bool saveActiveAsWithOptions(const QString& path,
                                 SaveFormatKind hint = SaveFormatKind::None,
                                 bool backgroundAllowed = false);
    bool saveInBackground() const { return saveInBackground_; }
    void setSaveInBackground(bool on) { saveInBackground_ = on; }
    bool resolvePendingSave(PictureView* view);
    bool saveResolutionNeedsPrompt(PictureView* view) const;
    void acknowledgeSaveResolution(PictureView* view);
    bool saveCopyWithDialog();
    bool saveCopyAs(const QString& path, std::optional<bool> includeMerged = std::nullopt,
                    int formatId = -1, const SaveFormatOptions* jpeg2000 = nullptr,
                    std::optional<bool> copyEmbed = std::nullopt);
    bool saveCopyAsWithOptions(const QString& path,
                               SaveFormatKind hint = SaveFormatKind::None);
    bool confirmFeatureWarning(const QString& path, PictureView& view, const QString& title);
    // True, after saying why, when `path` is OpenEXR and the document is not
    // 32-bit RGB or Grayscale.
    bool refuseExrDepth(const QString& path, PictureView& view, bool interactive);
    // False to keep the file at `path`: it holds content the document does not,
    // and the user, or a save without one, did not accept losing it.
    bool confirmOverwriteLoss(const QString& path, PictureView& view, bool interactive);
    bool confirmJpeg2000Options(PictureView& view, SaveFormatKind kind,
                                std::optional<bool>& embed, SaveFormatOptions& options);
    bool promptSaveFormatOptions(const QString& path,
                                 SaveFormatKind hint = SaveFormatKind::None);
    bool runSaveFormatDialog(SaveFormatKind kind, SaveFormatOptions& options);
    void rememberSaveFormatOptions(SaveFormatKind kind, const SaveFormatOptions& options);
    void applySaveRasterOptions(PictureView& view, SaveFormatKind kind,
                                const SaveFormatOptions& options);
    bool revertActive();
    // General > Auto-Update Open Documents.
    void setAutoUpdateDocuments(bool on);
    bool saveAllDocumentsForRestart();
    bool closeDocument(int index, bool interactive);
    bool closeActiveDocument(bool interactive);
    bool editSmartObjectContents(const QString& layerPath);

    // PDF.
    bool savePdfWithDialog(const QString& path, bool copy = false,
                           const QJsonObject& stepOptions = {});
    quint64 startOpenPdfPath(const QString& path, bool interactive = true);
    void showPdfPresets();

    // Generic PDF/EPS import and File > Open As.
    quint64 startImportEpsPath(const QString& path, bool interactive = true);
    quint64 startImportSvgPath(const QString& path, bool interactive = true);
    void showOpenAsDialog();
    quint64 startOpenAsPath(const QString& path, int formatIndex);
    bool openAsPath(const QString& path, int formatIndex);

    // Recent files (the menu actions stay on the frame until the registrar).
    const QStringList& recentFiles() const { return recent_; }
    // Whether an open (including a PDF probe that has no tab yet) is running.
    bool opensPending() const { return openCount_ > 0; }
    void setRecentFiles(const QStringList& files);
    void rememberRecent(const QString& path);
    void openRecent(const QString& path);

    // Crash recovery.
    void enableRecovery();
    // Start tracking `view`'s unsaved changes for the autosave tick.
    void trackRecovery(PictureView* view);
    void setAutoSaveRecovery(bool on, int minutes);
    bool autoSaveRecovery() const { return autoSaveRecovery_; }
    int autoSaveMinutes() const { return autoSaveMinutes_; }
    int nativeSaveCompatibility() const { return static_cast<int>(nativeSaveCompatibility_); }
    void setNativeSaveCompatibility(int choice);
    // Save Camera Raw Settings In (#401): 0 the Camera Raw database, 1 sidecar
    // ".xmp" files.
    int rawSettingsStore() const { return rawSettingsStore_; }
    void setRawSettingsStore(int store) { rawSettingsStore_ = store == 1 ? 1 : 0; }
    bool rawIgnoreDngSidecar() const { return rawIgnoreDngSidecar_; }
    void setRawIgnoreDngSidecar(bool on) { rawIgnoreDngSidecar_ = on; }
    void offerRecovery();
    int recoverOrphans();
    void autosaveRecovery();
    void shutdownRecovery();
    QString recoverySessionDirForTest() const;

    // Test seams.
    void setSaveFormatDialogForTest(
        std::function<bool(SaveFormatKind, SaveFormatOptions&)> hook)
    {
        saveFormatDialogForTest_ = std::move(hook);
    }
    void setGifDialogForTest(std::function<bool(PictureView*, SaveFormatOptions&)> hook)
    {
        gifDialogForTest_ = std::move(hook);
    }
    void setWarningDriverForTest(std::function<bool(const QString&, const QString&)> driver)
    {
        warningDriverForTest_ = std::move(driver);
    }
    void setPdfDialogDriverForTest(std::function<bool(QDialog&)> driver)
    {
        pdfDialogDriver_ = std::move(driver);
    }
    // Test seam: answer the Embed Color Profile dialog; false cancels.
    void setProfileDialogForTest(std::function<bool(bool, bool&)> hook)
    {
        profileDialogForTest_ = std::move(hook);
    }
    // Test seam: answer the feature-loss warning; false cancels.
    void setFeatureWarningForTest(std::function<bool()> hook)
    {
        featureWarningForTest_ = std::move(hook);
    }
    // Test seam: answer the GIF Indexed Color dialog; false cancels.
    void setGifDialogDriverForTest(std::function<bool(IndexedColorDialog&)> driver)
    {
        gifDialogDriver_ = std::move(driver);
    }
    void setPdfViewerForTest(std::function<void(const QString&)> viewer)
    {
        pdfViewer_ = std::move(viewer);
    }
    void setImportDialogDriverForTest(std::function<bool(QDialog&)> driver)
    {
        importDialogDriver_ = std::move(driver);
    }
    void setVectorEditorLauncherForTest(std::function<bool(const QString&)> launcher)
    {
        vectorEditorLauncher_ = std::move(launcher);
    }

Q_SIGNALS:
    void recentFilesChanged();
    void opensPendingChanged();
    void documentOpenFinished(quint64 token, int outcome, const QString& error,
                              quint32 code, bool memoryRefused);
    void documentOpenDisplayFinished(quint64 token, int outcome, const QString& error,
                                     const QString& displayError);

private:
    enum class NativeSaveCompatibility { Always, Ask, Never };
    std::optional<bool> chooseMergedImage(const QString& path, const PictureView& view);
    bool confirmSaveProfile(const QString& path, PictureView& view,
                            std::optional<bool>& embed, SaveFormatKind kind);
    // A PDF probe that has no tab yet. `token` is the open the caller waits on;
    // `password` is the one already accepted, if any.
    struct PdfProbe {
        quint64 token = 0;
        QString path;
        bool interactive = true;
        QString password;
    };

    // One open Edit Contents editor: the private PSB tab, the document that owns
    // the edited layer, and the per-session temporary file holding the source.
    struct SmartObjectEditSession {
        QPointer<PictureView> editor;
        QPointer<PictureView> origin;
        QString layerPath;
        QString file;
        quint64 generation = 0;
        quint64 sourceIdentity = 0;
        std::shared_ptr<QTemporaryDir> temp;
    };
    bool saveEmbeddedContents(SmartObjectEditSession session);

    struct LinkedSmartObjectEditSession {
        QPointer<PictureView> editor;
        QPointer<PictureView> origin;
        QString path;
        QString sourceId;
        QString location;
        quint64 generation = 0;
    };
    bool editLinkedContents(PictureView& origin, const QString& layerPath, const QString& path);
    bool isLinkedSourceSave(PictureView* view, const QString& path) const;
    void refreshLinkedParentsAfterSave(PictureView* view, const QString& path);

    struct VectorEditSession {
        QPointer<PictureView> origin;
        QPointer<QDialog> dialog;
    };
    bool editVectorContents(PictureView& origin, const QString& layerPath, const QString& suffix);

    quint64 nextOpenToken();
    int indexOfView(PictureView* view) const;
    // Reload `view` from its file as one undoable Revert state.
    bool reloadFromFile(PictureView* view);
    bool canAutoUpdate(PictureView* view) const;
    void beginOpenCursor();
    void endOpenCursor();
    void finishLoadedDocument(int index);
    void finishOpen(quint64 token, OpenOutcome outcome, const QString& error = QString(),
                    quint32 code = 0, bool memoryRefused = false,
                    const QString& displayError = QString());
    OpenOutcome waitForOpen(quint64 token, bool* memoryRefused = nullptr);
    void cancelOpen(int index);
    void restorePreviousTab(PictureView* view);
    void onOpenDetected(PictureView* view);
    void onOpenProgress(PictureView* view, int percent, const QString& phase);
    void onOpenFinished(PictureView* view, const QString& status,
                        const QStringList& warnings, quint32 code, bool memoryRefused);
    void reportOpenFailure(int index, const QString& status);
    // Camera raw opens (#400): decode, then the Pictura Raw dialog when
    // `interactive`, then the develop.
    quint64 startOpenRawPath(const QString& path, bool interactive);
    void developRawOpen(PictureView* view, bool interactive);
    // Write the dialog's settings as the raw file's record and report a
    // fallback, a failure, or (for Done) the save in the status bar.
    void saveRawSettings(PictureView* view, quint64 token, const QString& name,
                         const QString& settings, bool saveOnly);
    // Reopen the raw dialog on the raw file a Smart Object embeds (#1466).
    // True when OK redeveloped the layer.
    bool editRawContents(PictureView& origin, const QString& layerPath);
    void handlePdfProbeFinished(PictureView* view, const PdfProbe& probe,
                                const QString& status, const QStringList& warnings);
    void startPdfProbe(const QString& path, bool interactive, const QString& password,
                       quint64 token);
    OpenOutcome importPdfPathWithToken(const QString& path, bool interactive,
                                       const QString& knownPassword, quint64 token);
    bool runPdfDialog(QDialog& dialog);
    bool runImportDialog(QDialog& dialog);
    void reportSvgWarnings(quint64 token);
    bool askPdfPassword(const QString& path, bool refused, QString& password);
    void reportImportError(const QString& path, const QString& reason);
    void alertMissingFonts(PictureView* view);
    void onAboutToRemoveDocument(int index);

    void attachRecovery(PictureView* view);
    void pollRecoveryStatus();
    void dropRecoverySnapshot(PictureView* view);
    void forgetRecovery(PictureView* view);
    void recordCommand(const char* id, const QJsonObject& values);

    DocumentRegistry& documents_;
    QWidget* dialogParent_ = nullptr;
    Hooks hooks_;

    QList<SmartObjectEditSession> editSessions_;
    QList<LinkedSmartObjectEditSession> linkedEditSessions_;
    QList<VectorEditSession> vectorEditSessions_;
    std::function<bool(const QString&)> vectorEditorLauncher_;
    // PDF probes that have no tab yet, keyed by their temporary view.
    QHash<PictureView*, PdfProbe> pdfProbes_;
    // Raw opens in flight, keyed by their loading view: whether the open shows
    // the Pictura Raw dialog.
    QHash<PictureView*, bool> rawOpens_;
    struct RawBatchItem {
        QString settings;
        QString workflow;
        bool object;
    };
    QHash<quint64, RawBatchItem> rawBatch_;
    // Views whose open signals are already wired (a PDF probe's view becomes a
    // tab, so it is wired once).
    QSet<PictureView*> openWired_;
    // Per-open side data that must outlive the tab's removal.
    QHash<quint64, QString> openSourcePaths_;
    QHash<quint64, QStringList> openWarnings_;
    // SVG opens whose warnings show in an alert rather than the status bar.
    QSet<quint64> svgWarningTokens_;
    // A raw open's settings-save fallback or failure, shown with the open's
    // own notice so that notice does not replace it.
    QHash<quint64, QString> rawSaveNotices_;
    // A per-open failure message for routes that must not fail silently (Open
    // As's "format mismatch or damaged file.").
    QHash<quint64, QString> openFailureMessages_;
    QSet<quint64> reportFailureTokens_;
    QSet<quint64> finishedOpens_;
    QHash<quint64, QString> recordOpenPaths_;
    bool suppressProfileWarnings_ = false;
    // Opens that own a busy-cursor reference (the outer open, not a PDF page).
    QSet<quint64> cursorTokens_;
    quint64 nextOpenToken_ = 1;
    int openCount_ = 0;
    int openDelayForTest_ = 0;
    bool nextNativeOpenPanicForTest_ = false;

    struct PendingSave {
        QString path;
        QString destination;
        quint64 recordingToken = 0;
        QElapsedTimer elapsed;
    };
    bool canStartNativeSave(PictureView* view, const QString& destination);
    bool startBackgroundSave(PictureView* view, const QString& path,
                             std::optional<bool> includeMerged, int formatId);
    void pollBackgroundSaves();
    bool finishBackgroundSave(PictureView* view);
    bool applySaveResult(PictureView* view, const QString& path, int outcome,
                         bool background = false, quint32 code = 0,
                         bool native = false, int admission = 0);
    QHash<PictureView*, PendingSave> backgroundSaves_;
    QSet<PictureView*> unresolvedSaveFailures_;
    QSet<QString> synchronousDestinations_;
    QTimer* saveTimer_ = nullptr;
    bool saveInBackground_ = true;

    QJsonObject saveFormatOptions_;
    QHash<PictureView*, SaveFormatKind> lastSaveKinds_;
    std::function<bool(SaveFormatKind, SaveFormatOptions&)> saveFormatDialogForTest_;
    std::function<bool(PictureView*, SaveFormatOptions&)> gifDialogForTest_;
    std::function<bool(const QString&, const QString&)> warningDriverForTest_;
    std::function<bool(bool, bool&)> profileDialogForTest_;
    std::function<bool()> featureWarningForTest_;
    std::function<bool(IndexedColorDialog&)> gifDialogDriver_;
    std::function<bool(QDialog&)> pdfDialogDriver_;
    std::function<bool(QDialog&)> importDialogDriver_;
    std::function<void(const QString&)> pdfViewer_;

    QStringList recent_;

    std::unique_ptr<DocumentAutoUpdate> autoUpdate_;
    std::unique_ptr<RecoveryStore> recovery_;
    QTimer* autosaveTimer_ = nullptr;
    QHash<PictureView*, int> recoveryIds_;
    QTimer* recoveryStatusTimer_ = nullptr;
    QSet<PictureView*> recoveryWarned_;
    int recoveryCounter_ = 0;
    bool autoSaveRecovery_ = true;
    int autoSaveMinutes_ = 10;
    NativeSaveCompatibility nativeSaveCompatibility_ = NativeSaveCompatibility::Always;
    int rawSettingsStore_ = 0;
    bool rawIgnoreDngSidecar_ = false;
};

} // namespace pictura
