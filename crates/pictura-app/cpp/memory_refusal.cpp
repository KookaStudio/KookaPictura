#include "memory_refusal.h"

#include "system_info.h"

#include <QtCore/QCoreApplication>
#include <QtCore/QJsonDocument>
#include <QtCore/QJsonObject>
#include <QtWidgets/QApplication>
#include <QtWidgets/QMainWindow>
#include <QtWidgets/QStatusBar>

namespace pictura {

QString memoryRefusalMessage(const QString& action)
{
    return memoryShortfallMessage(
        action, QCoreApplication::translate("pictura",
                                            "Could not %1: not enough memory. Close other "
                                            "documents or free memory, then try again.")
                    .arg(action));
}

QString memoryLimitNote()
{
    const QJsonObject status = QJsonDocument::fromJson(memory_status_json().toUtf8()).object();
    if (status.value(QStringLiteral("limit")).toString() != QStringLiteral("usage")) {
        return {};
    }
    return QCoreApplication::translate("pictura",
                                       "Kooka Pictura's Memory Usage limit (%1 % of memory, %2) "
                                       "is reached. Raise Memory Usage in Edit > Preferences > "
                                       "Performance, or close other documents, then try again.")
        .arg(status.value(QStringLiteral("usage_percent")).toInt())
        .arg(formatBytes(quint64(status.value(QStringLiteral("ceiling")).toDouble())));
}

QString controlMemoryRefusal()
{
    if (memoryLimitNote().isEmpty()) {
        return QStringLiteral("not enough memory");
    }
    return QStringLiteral("not enough memory: the Memory Usage limit (%1 %) is reached; raise it "
                          "in Edit > Preferences > Performance")
        .arg(memory_usage_percent());
}

QString memoryShortfallMessage(const QString& action, const QString& hostWording)
{
    const QString note = memoryLimitNote();
    if (note.isEmpty()) {
        return hostWording;
    }
    return QCoreApplication::translate("pictura", "Could not %1: not enough memory.").arg(action)
        + QLatin1Char(' ') + note;
}

QString scratchRefusalMessage(const QString& action)
{
    return QCoreApplication::translate("pictura",
                                       "Could not %1: image data could not be read back from "
                                       "the scratch disk. Check the scratch disks, then try "
                                       "again.")
        .arg(action);
}

QString scratchFullRefusalMessage(const QString& action)
{
    return QCoreApplication::translate("pictura",
                                       "Could not %1: the scratch disks are full. Free space "
                                       "on the scratch disks, then try again.")
        .arg(action);
}

QString refusalMessage(Refusal reason, const QString& memory, const QString& scratchFull,
                       const QString& unreadable)
{
    switch (reason) {
    case Refusal::Memory: return memory;
    case Refusal::ScratchFull: return scratchFull;
    case Refusal::ScratchUnreadable: return unreadable;
    case Refusal::None: break;
    }
    return {};
}

QString refusalMessage(Refusal reason, const QString& action)
{
    return refusalMessage(reason, memoryRefusalMessage(action), scratchFullRefusalMessage(action),
                          scratchRefusalMessage(action));
}

QString commitRefusalMessage(const QString& action)
{
    const Refusal reason = last_refusal();
    if (reason != Refusal::Memory && reason != Refusal::ScratchFull) {
        return {};
    }
    return refusalMessage(reason, action);
}

namespace {

QMainWindow* mainWindowOf(QWidget* within)
{
    if (auto* main = qobject_cast<QMainWindow*>(within ? within->window() : nullptr)) {
        return main;
    }
    for (QWidget* top : QApplication::topLevelWidgets()) {
        if (auto* main = qobject_cast<QMainWindow*>(top)) {
            return main;
        }
    }
    return nullptr;
}

} // namespace

bool reportRefusal(QWidget* within, Refusal reason, const QString& action)
{
    if (reason == Refusal::None) {
        return false;
    }
    if (QMainWindow* main = mainWindowOf(within)) {
        main->statusBar()->showMessage(refusalMessage(reason, action), 6000);
    }
    return true;
}

bool reportMemoryRefusal(QWidget* within, const QString& action)
{
    return reportRefusal(within, last_refusal(), action);
}

bool reportCommitRefusal(QWidget* within, const QString& action)
{
    const Refusal reason = last_refusal();
    if (reason != Refusal::Memory && reason != Refusal::ScratchFull) {
        return false;
    }
    return reportRefusal(within, reason, action);
}

} // namespace pictura
