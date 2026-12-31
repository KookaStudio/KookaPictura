// Revert, document close, and smart-object edit sessions.
#include "import_save_coordinator.h"

#include "api/document_api.h"
#include "api/document_bridge.h"
#include "api/engine_bridge.h"
#include "api/layers_bridge.h"
#include "dialogs.h"
#include "document_auto_update.h"
#include "document_command.h"
#include "document_registry.h"
#include "session.h"

#include <QtCore/QDir>
#include <QtCore/QFileInfo>
#include <QtCore/QRegularExpression>
#include <QtCore/QTemporaryDir>
#include <QtCore/QUrl>
#include <QtGui/QDesktopServices>
#include <QtWidgets/QApplication>
#include <QtWidgets/QDialog>
#include <QtWidgets/QDialogButtonBox>
#include <QtWidgets/QLabel>
#include <QtWidgets/QMessageBox>
#include <QtWidgets/QPushButton>
#include <QtWidgets/QVBoxLayout>

#include <algorithm>

namespace pictura {
namespace {

QString embeddedEditorFileName(QString name)
{
    name.replace(QRegularExpression(QStringLiteral(R"([<>:"/\\|?*\p{Cc}])")),
                 QStringLiteral("_"));
    name = name.trimmed().left(60);
    if (!name.isEmpty() && name.at(name.size() - 1).isHighSurrogate()) {
        name.chop(1);
    }
    if (name.isEmpty() || name == QLatin1String(".") || name == QLatin1String("..")) {
        name = QStringLiteral("Smart Object");
    }
    return name + QStringLiteral(".psb");
}

} // namespace

bool ImportSaveCoordinator::revertActive()
{
    return reloadFromFile(documents_.activeView());
}

void ImportSaveCoordinator::setAutoUpdateDocuments(bool on)
{
    autoUpdate_->setEnabled(on);
}

bool ImportSaveCoordinator::canAutoUpdate(PictureView* view) const
{
    return !backgroundSaves_.contains(view) && synchronousDestinations_.isEmpty()
        && !QApplication::activeModalWidget() && !document_job_pending(*view)
        && !document_api::saveRunning(*view) && !view->transform_session_active()
        && !(hooks_.toolBusy && hooks_.toolBusy(view));
}

bool ImportSaveCoordinator::reloadFromFile(PictureView* view)
{
    const int index = indexOfView(view);
    if (index < 0 || backgroundSaves_.contains(view)) {
        return false;
    }
    const QString path = document_api::filePath(*view);
    if (path.isEmpty()) {
        return false;
    }
    // Reload in place through the Rust edge: decode first, preserve history and
    // file identity, then append one undoable Revert state.
    autoUpdate_->noteReading(view, path);
    const bool reloaded = document_api::revert(*view, path);
    if (!reloaded) {
        const QString reason = image_refusal(path);
        if (!reason.isEmpty() && hooks_.showStatus) {
            hooks_.showStatus(tr("Could not revert to %1: %2")
                                  .arg(QFileInfo(path).fileName(), reason), 0);
        }
        return false;
    }
    autoUpdate_->noteRead(view);
    acknowledgeSaveResolution(view);
    dropRecoverySnapshot(view);
    lastSaveKinds_.remove(view);
    documents_.updateTabTitle(index);
    if (hooks_.requestRefresh) {
        hooks_.requestRefresh();
    }
    if (!view->open_notice().isEmpty() && hooks_.showStatus) {
        hooks_.showStatus(view->open_notice(), 0);
    }
    return true;
}

bool ImportSaveCoordinator::saveAllDocumentsForRestart()
{
    for (int i = 0; i < documents_.count(); ++i) {
        PictureView* view = documents_.viewAt(i);
        resolvePendingSave(view);
        if (!documents_.isDocumentDirty(i) && !saveResolutionNeedsPrompt(view)) {
            continue;
        }
        switch (askUnsaved(dialogParent_, documents_.documentName(i))) {
        case UnsavedChoice::Cancel:
            return false;
        case UnsavedChoice::Save:
            documents_.setActiveIndex(i);
            if (!saveActive() || documents_.isDocumentDirty(i)) {
                return false;
            }
            break;
        case UnsavedChoice::Discard:
            break;
        }
    }
    return true;
}

bool ImportSaveCoordinator::closeDocument(int index, bool interactive)
{
    if (index < 0 || index >= documents_.count()) {
        return false;
    }
    if (documents_.isLoading(index)) {
        cancelOpen(index);
        return true;
    }
    const QPointer<PictureView> view(documents_.viewAt(index));
    if (!view) {
        return false;
    }
    if (hooks_.commitTextEdit) {
        hooks_.commitTextEdit(view.data());
        if (!view) {
            return true;
        }
    }
    resolvePendingSave(view.data());
    index = documents_.indexOfView(view.data());
    if (index < 0) {
        return true;
    }
    if (interactive && (documents_.isDocumentDirty(index) || saveResolutionNeedsPrompt(view))) {
        switch (askUnsaved(dialogParent_, documents_.documentName(index))) {
        case UnsavedChoice::Cancel:
            return false;
        case UnsavedChoice::Save:
            index = documents_.indexOfView(view.data());
            if (index < 0) {
                return true;
            }
            documents_.setActiveIndex(index);
            if (!saveActive()) {
                return false;
            }
            index = documents_.indexOfView(view.data());
            if (index >= 0 && documents_.isDocumentDirty(index)) {
                return false;
            }
            break;
        case UnsavedChoice::Discard:
            break;
        }
    }
    index = documents_.indexOfView(view.data());
    if (index >= 0) {
        lastSaveKinds_.remove(view.data());
        documents_.removeDocument(index);
    }
    return true;
}

bool ImportSaveCoordinator::closeActiveDocument(bool interactive)
{
    return closeDocument(documents_.activeIndex(), interactive);
}

bool ImportSaveCoordinator::editSmartObjectContents(const QString& layerPath)
{
    PictureView* origin = documents_.activeView();
    if (!origin || layerPath.isEmpty()
        || !origin->layer_can_edit_smart_object_contents(layerPath)) {
        return false;
    }
    const QString linked = linked_source_editor_path(*origin, layerPath);
    if (!linked.isEmpty()) {
        return editLinkedContents(*origin, layerPath, linked);
    }
    const QString suffix = vector_smart_object_suffix(*origin, layerPath);
    if (!suffix.isEmpty()) {
        return editVectorContents(*origin, layerPath, suffix);
    }
    if (!raw_smart_object_suffix(*origin, layerPath).isEmpty()) {
        return editRawContents(*origin, layerPath);
    }
    const quint64 identity = embedded_source_identity(*origin, layerPath);
    if (!identity) {
        return false;
    }
    const auto temp = std::make_shared<QTemporaryDir>(
        QDir::temp().filePath(QStringLiteral("pictura-smart-object-XXXXXX")));
    if (!temp->isValid()) {
        return false;
    }
    const QString name = embeddedEditorFileName(layer_name_for_path(*origin, layerPath));
    const QString file = temp->filePath(name);
    if (!write_embedded_editor_psb(*origin, layerPath, file)) {
        return false;
    }
    auto* editor = new PictureView(dialogParent_);
    if (!document_api::open(*editor, file) || !compatibility_reason(*editor).isEmpty()) {
        delete editor;
        return false;
    }
    editSessions_.append({editor, origin, layerPath, file, origin->document_generation(), identity, temp});
    // The Rust view owns the private backing path. Keeping it out of the
    // registry's user paths keeps it out of Recent and normal Save As history.
    documents_.addDocument(editor, QString(), true, name);
    return true;
}

bool ImportSaveCoordinator::editLinkedContents(PictureView& origin, const QString& layerPath,
                                               const QString& path)
{
    const QPointer<PictureView> parent(&origin);
    const QString id = relink_source_id(origin, layerPath);
    const QString location = relink_source_location(origin, id);
    const quint64 generation = origin.document_generation();
    const QString local = QDir::cleanPath(path);
    if (id.isEmpty() || location.isEmpty()
        || QDir::cleanPath(documents_.activeFilePath()) == local) {
        return false;
    }

    for (const auto& session : linkedEditSessions_) {
        if (session.origin == parent && session.generation == generation
            && session.sourceId == id && session.location == location && session.editor) {
            const int index = documents_.indexOfView(session.editor);
            if (index >= 0 && documents_.documentPath(index) == local) {
                documents_.setActiveIndex(index);
                return true;
            }
        }
    }

    QMessageBox consent(QMessageBox::Question, tr("Edit Linked Contents"),
        tr("Open this linked source for editing? Saving in place writes to this file and updates the linked object."),
        QMessageBox::NoButton, dialogParent_);
    consent.setObjectName(QStringLiteral("linkedEditContentsConsent"));
    consent.setTextFormat(Qt::PlainText);
    consent.setInformativeText(local);
    auto* open = consent.addButton(tr("Open Linked Source"), QMessageBox::AcceptRole);
    auto* cancel = consent.addButton(QMessageBox::Cancel);
    consent.setDefaultButton(cancel);
    consent.exec();
    if (consent.clickedButton() != open || !parent || documents_.activeView() != parent.data()
        || parent->document_generation() != generation
        || relink_source_id(*parent, layerPath) != id
        || relink_source_location(*parent, id) != location) {
        return false;
    }

    const QFileInfo file(local);
    const QString parentFile = documents_.activeFilePath();
    if (!file.isFile() || file.isSymLink()
        || (!parentFile.isEmpty() && file.canonicalFilePath() == QFileInfo(parentFile).canonicalFilePath())
        || inspect_linked_source(*parent, id, location, generation) >= 2) {
        if (hooks_.showStatus) {
            hooks_.showStatus(tr("The linked source could not be opened for editing."), 6000);
        }
        return false;
    }
    PictureView* editor = nullptr;
    for (int i = 0; i < documents_.count(); ++i) {
        if (documents_.documentPath(i) == local) {
            editor = documents_.viewAt(i);
            break;
        }
    }
    if (!editor) {
        editor = new PictureView(dialogParent_);
        const bool opened = isNativeDocumentPath(local)
            ? document_api::open(*editor, local) : document_api::openImage(*editor, local);
        if (!opened || !compatibility_reason(*editor).isEmpty()) {
            delete editor;
            if (hooks_.showStatus) {
                hooks_.showStatus(tr("The linked source could not be opened for editing."), 6000);
            }
            return false;
        }
    }
    linkedEditSessions_.append({editor, parent, local, id, location, generation});
    const int existing = documents_.indexOfView(editor);
    if (existing >= 0) {
        documents_.setActiveIndex(existing);
    } else {
        documents_.addDocument(editor, local, true);
    }
    return true;
}

bool ImportSaveCoordinator::isLinkedSourceSave(PictureView* view, const QString& path) const
{
    const QString local = QDir::cleanPath(path);
    return std::any_of(linkedEditSessions_.cbegin(), linkedEditSessions_.cend(),
        [&](const LinkedSmartObjectEditSession& session) {
            return session.editor == view && session.path == local;
        });
}

void ImportSaveCoordinator::refreshLinkedParentsAfterSave(PictureView* view, const QString& path)
{
    const QString local = QDir::cleanPath(path);
    const auto sessions = linkedEditSessions_;
    bool failed = false;
    for (const auto& session : sessions) {
        if (session.editor != view || session.path != local || !session.origin
            || session.origin->document_generation() != session.generation
            || relink_source_location(*session.origin, session.sourceId) != session.location) {
            continue;
        }
        const bool updated = runSourceCommand(dialogParent_, *session.origin,
            tr("Update Linked Source"), [&](PictureView& origin) {
                return refresh_linked_source(origin, session.sourceId, session.location,
                                             session.generation);
            });
        failed = failed || !updated;
    }
    if (failed && hooks_.showStatus) {
        hooks_.showStatus(tr("The source was saved, but a linked preview could not be updated."), 8000);
    }
}

bool ImportSaveCoordinator::editVectorContents(PictureView& origin, const QString& layerPath,
                                                const QString& suffix)
{
    const QString id = vector_smart_object_id(origin, layerPath);
    const auto revision = vector_edit_revision(origin, id);
    const auto generation = origin.document_generation();
    const auto temp = std::make_shared<QTemporaryDir>();
    const QString source = temp->filePath(QStringLiteral("contents.") + suffix);
    if (id.isEmpty() || revision == 0 || !temp->isValid()
        || !origin.export_smart_object_contents(layerPath, source)) {
        QMessageBox::warning(dialogParent_, tr("Edit Contents"),
                             tr("Could not prepare the artwork for editing."));
        return false;
    }
    const bool launched = vectorEditorLauncher_
        ? vectorEditorLauncher_(source)
        : QDesktopServices::openUrl(QUrl::fromLocalFile(source));
    if (!launched) {
        temp->remove();
        QMessageBox::warning(dialogParent_, tr("Edit Contents"),
                             tr("Could not open the artwork in the associated application."));
        return false;
    }
    auto* dialog = new QDialog(dialogParent_);
    dialog->setObjectName(QStringLiteral("vectorEditContents"));
    dialog->setWindowTitle(tr("Edit Contents"));
    dialog->setAttribute(Qt::WA_DeleteOnClose);
    auto* layout = new QVBoxLayout(dialog);
    auto* label = new QLabel(tr("Save the artwork in the external editor, then select Apply."),
                             dialog);
    label->setWordWrap(true);
    layout->addWidget(label);
    auto* buttons = new QDialogButtonBox(QDialogButtonBox::Apply | QDialogButtonBox::Discard,
                                         dialog);
    layout->addWidget(buttons);
    auto* apply = buttons->button(QDialogButtonBox::Apply);
    auto* discard = buttons->button(QDialogButtonBox::Discard);
    apply->setObjectName(QStringLiteral("vectorEditApply"));
    discard->setObjectName(QStringLiteral("vectorEditDiscard"));
    connect(discard, &QPushButton::clicked, dialog, &QDialog::reject);
    connect(dialog, &QDialog::finished, dialog, [temp]() { temp->remove(); });

    const QPointer<PictureView> target(&origin);
    const QPointer<QDialog> sessionDialog(dialog);
    const QPointer<QPushButton> applyButton(apply);
    const QPointer<QWidget> progressParent(dialogParent_);
    connect(apply, &QPushButton::clicked, dialog,
            [target, sessionDialog, applyButton, progressParent, id, source, generation,
             expected = revision]() mutable {
        if (!target || target->document_generation() != generation) {
            QMessageBox::warning(sessionDialog, tr("Edit Contents"),
                                 tr("The original document is no longer available."));
            return;
        }
        applyButton->setEnabled(false);
        bool closed = false;
        const auto onClose = QObject::connect(
            sessionDialog.data(), &QDialog::finished, target.data(), [&closed, target](int) {
                closed = true;
                document_job_cancel(*target);
            });
        const bool applied = runSourceCommand(progressParent, *target, tr("Edit Contents"),
                                               [&](PictureView& view) {
            return start_vector_edit(view, id, expected, source);
        });
        QObject::disconnect(onClose);
        if (closed || !target || !sessionDialog) {
            return;
        }
        if (applyButton) {
            applyButton->setEnabled(true);
        }
        if (applied) {
            expected = vector_edit_revision(*target, id);
        } else {
            QMessageBox::warning(sessionDialog, tr("Edit Contents"),
                                 tr("Could not apply the edited artwork. Check that the source "
                                    "still exists and contains the selected page."));
        }
    });
    for (int i = vectorEditSessions_.size() - 1; i >= 0; --i) {
        if (!vectorEditSessions_.at(i).dialog) {
            vectorEditSessions_.removeAt(i);
        }
    }
    vectorEditSessions_.append(VectorEditSession{target, sessionDialog});
    dialog->show();
    return true;
}

} // namespace pictura
