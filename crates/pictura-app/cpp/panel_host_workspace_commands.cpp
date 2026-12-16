// User workspaces as registry commands (so Edit > Keyboard Shortcuts and the
// Menus tab reach them), and Rename Workspace, which keeps the command id.

#include "panel_host.h"

#include "command_ids.h"
#include "commands.h"
#include "workspace_store.h"

#include <utility>

namespace pictura {
namespace {

const QString kUserKind = QStringLiteral("user");

} // namespace

QString PanelHost::workspaceCommandId(const QString& recordId)
{
    return QStringLiteral("window.workspace.") + recordId;
}

QString PanelHost::workspaceCommandIdFor(const QString& name) const
{
    const int index = workspaceIndexOf(name);
    if (index < 0 || workspaceStore_.workspaces.at(index).kind != kUserKind) {
        return QString();
    }
    return workspaceCommandId(workspaceStore_.workspaces.at(index).id);
}

void PanelHost::registerWorkspaceCommands()
{
    if (!workspacesInitialized_) {
        WorkspaceStore loaded;
        if (loadWorkspaceStore(&loaded)) {
            workspaceStore_ = loaded;
        }
    }
    syncWorkspaceCommands();
}

void PanelHost::syncWorkspaceCommands()
{
    if (!commands_) {
        return;
    }
    QStringList wanted;
    for (const WorkspaceRecord& record : workspaceStore_.workspaces) {
        if (record.kind == kUserKind) {
            wanted.append(workspaceCommandId(record.id));
        }
    }
    for (const QString& id : std::as_const(workspaceCommandIds_)) {
        if (!wanted.contains(id)) {
            commands_->remove(id);
        }
    }
    QStringList present;
    for (const QString& id : std::as_const(workspaceCommandIds_)) {
        if (wanted.contains(id)) {
            present.append(id);
        }
    }

    QString after = QString::fromLatin1(command_ids::WindowWorkspaceTypography);
    for (const WorkspaceRecord& record : workspaceStore_.workspaces) {
        if (record.kind != kUserKind) {
            continue;
        }
        const QString id = workspaceCommandId(record.id);
        if (!present.contains(id)) {
            CommandSpec spec;
            spec.id = id;
            spec.path = {QStringLiteral("Window"), QStringLiteral("Workspace"), record.name};
            spec.label = record.name;
            spec.implemented = true;
            spec.checkable = true;
            commands_->insertAfter(spec, after);
            // Looked up by record id when run, so a rename needs no rewiring.
            const QString recordId = record.id;
            const auto name = [this, recordId]() {
                for (const WorkspaceRecord& r : workspaceStore_.workspaces) {
                    if (r.id == recordId) {
                        return r.name;
                    }
                }
                return QString();
            };
            commands_->setHandler(id, [this, name]() {
                const QString target = name();
                if (!target.isEmpty()) {
                    switchWorkspace(target);
                }
            });
            commands_->setCheckedProvider(id, [this, name]() {
                const QString target = name();
                return !target.isEmpty() && target == workspaceStore_.activeWorkspace;
            });
        }
        commands_->setLabel(id, record.name);
        after = id;
    }
    workspaceCommandIds_ = wanted;
}

QString PanelHost::renameWorkspaceNameError(const QString& name, const QString& newName) const
{
    if (newName.trimmed() == name) {
        return QString();
    }
    return workspaceNameError(newName);
}

bool PanelHost::renameWorkspace(const QString& name, const QString& newName)
{
    const int index = workspaceIndexOf(name);
    if (index < 0 || workspaceStore_.workspaces.at(index).kind != kUserKind
        || !renameWorkspaceNameError(name, newName).isEmpty()) {
        return false;
    }
    const QString trimmed = newName.trimmed();
    if (trimmed == name) {
        return true;
    }
    workspaceStore_.workspaces[index].name = trimmed;
    if (workspaceStore_.activeWorkspace == name) {
        workspaceStore_.activeWorkspace = trimmed;
    }
    saveWorkspaceStore(workspaceStore_);
    syncWorkspaceCommands();
    if (commands_) {
        commands_->refresh();
    }
    updateWorkspaceSwitcher();
    return true;
}

} // namespace pictura
