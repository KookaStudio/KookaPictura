// The file seam: open/save/import tokens, recent files, save-format options,
// smart-object edit sessions, and crash recovery live here. The frame keeps
// the chrome and forwards its entry points to this coordinator.

#include "import_save_coordinator.h"
#include "preferences.h"

#include "api/document_bridge.h"
#include "api/view_bridge.h"
#include "dialogs.h"
#include "document_auto_update.h"
#include "document_registry.h"
#include "icons.h"
#include "session.h"

#include <QtCore/QFileInfo>
#include <QtCore/QScopeGuard>
#include <QtCore/QTemporaryDir>
#include <QtWidgets/QApplication>
#include <QtWidgets/QDialog>

#include <utility>

namespace pictura {

ImportSaveCoordinator::ImportSaveCoordinator(DocumentRegistry& documents,
                                             QWidget* dialogParent, Hooks hooks,
                                             QObject* parent)
    : QObject(parent)
    , documents_(documents)
    , dialogParent_(dialogParent)
    , hooks_(std::move(hooks))
{
    autoUpdate_ = std::make_unique<DocumentAutoUpdate>(
        documents_,
        DocumentAutoUpdate::Hooks{
            [this](PictureView* view) { return canAutoUpdate(view); },
            [this](PictureView* view) {
                QApplication::setOverrideCursor(pictura::cursor(Qt::WaitCursor));
                const auto restore = qScopeGuard([] { QApplication::restoreOverrideCursor(); });
                return reloadFromFile(view);
            },
            [this](const QString& message) {
                if (hooks_.showStatus) {
                    hooks_.showStatus(message, 8000);
                }
            }});
    connect(&documents_, &DocumentRegistry::aboutToRemoveDocument, this,
            [this](int index) { onAboutToRemoveDocument(index); });
    connect(&documents_, &DocumentRegistry::documentsChanged, this, [this] {
        for (const DocEntry* entry : documents_.docs()) {
            if (entry->view && !entry->loading) {
                attachRecovery(entry->view);
            }
        }
        autoUpdate_->sync();
    });
}

ImportSaveCoordinator::~ImportSaveCoordinator()
{
    for (PictureView* view : backgroundSaves_.keys()) {
        save_finish_outcome(*view);
    }
    shutdownRecovery();
    editSessions_.clear();
    for (const auto& session : std::exchange(vectorEditSessions_, {})) {
        delete session.dialog.data();
    }
}

void ImportSaveCoordinator::saveState(SessionState& state, Preferences& prefs) const
{
    state.recent = recent_;
    state.saveFormatOptions = saveFormatOptions_;
    prefs.autoSaveRecovery = autoSaveRecovery_;
    prefs.saveInBackground = saveInBackground_;
    prefs.autoSaveMinutes = autoSaveMinutes_;
    prefs.nativeSaveCompatibility = nativeSaveCompatibility();
    prefs.rawSettingsStore = rawSettingsStore_;
    prefs.rawIgnoreDngSidecar = rawIgnoreDngSidecar_;
}

void ImportSaveCoordinator::loadState(const SessionState& state, const Preferences& prefs)
{
    recent_ = state.recent;
    setFileDialogRecentPaths(recent_);
    emit recentFilesChanged();
    saveFormatOptions_ = state.saveFormatOptions;
    autoSaveRecovery_ = prefs.autoSaveRecovery;
    saveInBackground_ = prefs.saveInBackground;
    autoSaveMinutes_ = prefs.autoSaveMinutes;
    setNativeSaveCompatibility(prefs.nativeSaveCompatibility);
    setRawSettingsStore(prefs.rawSettingsStore);
    setRawIgnoreDngSidecar(prefs.rawIgnoreDngSidecar);
    setAutoUpdateDocuments(prefs.autoUpdateDocuments);
}

void ImportSaveCoordinator::setNativeSaveCompatibility(int choice)
{
    nativeSaveCompatibility_ = choice >= 0 && choice <= 2
        ? static_cast<NativeSaveCompatibility>(choice) : NativeSaveCompatibility::Always;
}

void ImportSaveCoordinator::recordCommand(const char* id, const QJsonObject& values)
{
    if (hooks_.recordCommand) {
        hooks_.recordCommand(QString::fromLatin1(id), values);
    }
}

// Before the registry destroys a document, drop the state keyed by its view or
// open token: smart-object edit sessions, recovery snapshots, open signals,
// PDF probes, and per-open source/warning maps.
void ImportSaveCoordinator::onAboutToRemoveDocument(int index)
{
    DocEntry* entry = documents_.docAt(index);
    if (!entry) {
        return;
    }
    for (int i = editSessions_.size() - 1; i >= 0; --i) {
        const SmartObjectEditSession session = editSessions_.at(i);
        if (session.editor == entry->view) {
            editSessions_.removeAt(i);
        } else if (session.origin == entry->view) {
            editSessions_.removeAt(i);
            const int editor = documents_.indexOfView(session.editor.data());
            if (editor >= 0) {
                detach_smart_object_editor(*session.editor);
                documents_.setDocumentName(editor, QString());
            }
        }
    }
    linkedEditSessions_.removeIf([entry](const LinkedSmartObjectEditSession& session) {
        return session.editor == entry->view || session.origin == entry->view;
    });
    for (int i = vectorEditSessions_.size() - 1; i >= 0; --i) {
        const auto session = vectorEditSessions_.at(i);
        if (session.origin == entry->view) {
            if (session.dialog) {
                session.dialog->reject();
            }
            vectorEditSessions_.removeAt(i);
        }
    }
    resolvePendingSave(entry->view);
    acknowledgeSaveResolution(entry->view);
    forgetRecovery(entry->view);
    if (entry->view) {
        openWired_.remove(entry->view);
        pdfProbes_.remove(entry->view);
    }
    openSourcePaths_.remove(entry->token);
    openWarnings_.remove(entry->token);
    svgWarningTokens_.remove(entry->token);
    rawSaveNotices_.remove(entry->token);
}

} // namespace pictura

#include "moc_import_save_coordinator.cpp"
