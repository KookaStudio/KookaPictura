// Layer > Smart Objects: Reset Transform, Convert to Layers, and New Smart
// Object via Copy, over the active smart-object layer. Each edit is one undo
// state; the bridge refuses a layer whose embedded source does not parse.


#include "menu_registrar.h"

#include "commands.h"

#include "menu_registrar_internal.h"

#include "document_registry.h"
#include "import_save_coordinator.h"
#include "panel_host.h"
#include "pictura_raw_dialog.h"
#include "tools.h"

#include "api/document_bridge.h"
#include "api/engine_bridge.h"
#include "api/layers_api.h"
#include "api/layers_bridge.h"
#include "dialogs.h"
#include "document_command.h"
#include "document_window.h"
#include "panels/layers_panel.h"

#include <QtCore/QDataStream>
#include <QtCore/QDateTime>
#include <QtCore/QDir>
#include <QtCore/QFileInfo>
#include <QtCore/QPointer>
#include <QtCore/QSet>
#include <QtCore/QStringList>
#include <QtCore/QUrl>
#include <QtGui/QDesktopServices>
#include <QtWidgets/QPushButton>

#include <optional>

namespace pictura {

void MenuRegistrar::wireAdvancedSmartObjectActions()
{
    commands_->setHandler(command_ids::LayerSmartObjectConvertToLinked,
                          [this] { convertSmartObjectToLinked(layerAnchor()); });
    commands_->setEnabledProvider(command_ids::LayerSmartObjectConvertToLinked, [this] {
        const auto* view = activeView();
        return view && can_convert_linked_source(*view, layerAnchor());
    });
    commands_->setHandler(command_ids::LayerSmartObjectInspectLink,
                          [this] { inspectSmartObjectLink(layerAnchor()); });
    commands_->setEnabledProvider(command_ids::LayerSmartObjectInspectLink, [this] {
        const auto* view = activeView();
        return view && can_inspect_linked_source(*view, layerAnchor());
    });
    // Reset Transform needs an embedded PSD/PSB or developed raw source, Convert
    // to Layers a PSD/PSB one.
    const auto currentResettableSmartPath = [this]() -> QString {
        PictureView* view = activeView();
        const QString path = layerAnchor();
        if (!view || path.isEmpty() || !layer_can_reset_smart_object_transform(*view, path)) {
            return QString();
        }
        return path;
    };
    commands_->setHandler(command_ids::LayerSmartObjectResetTransform,
                          [this, currentResettableSmartPath]() {
                              if (PictureView* view = activeView()) {
                                  const QString path = currentResettableSmartPath();
                                  if (!path.isEmpty()) {
                                      smart_object_reset_transform(*view, path);
                                  }
                              }
                          });
    commands_->setEnabledProvider(command_ids::LayerSmartObjectResetTransform,
                                  [currentResettableSmartPath]() {
                                      return !currentResettableSmartPath().isEmpty();
                                  });

    const auto currentConvertibleToLayersPath = [this]() -> QString {
        PictureView* view = activeView();
        const QString path = layerAnchor();
        if (!view || path.isEmpty() || !layer_can_convert_smart_object_to_layers(*view, path)) {
            return QString();
        }
        return path;
    };
    commands_->setHandler(command_ids::LayerSmartObjectConvertToLayers,
                          [this, currentConvertibleToLayersPath]() {
                              if (PictureView* view = activeView()) {
                                  const QString path = currentConvertibleToLayersPath();
                                  if (!path.isEmpty()) {
                                      smart_object_convert_to_layers(*view, path);
                                  }
                              }
                          });
    commands_->setEnabledProvider(command_ids::LayerSmartObjectConvertToLayers,
                                  [currentConvertibleToLayersPath]() {
                                      return !currentConvertibleToLayersPath().isEmpty();
                                  });

    // New Smart Object via Copy needs a copyable embedded smart object; the
    // copy is selected after it is inserted.
    const auto currentCopyableSmartPath = [this]() -> QString {
        PictureView* view = activeView();
        const QString path = layerAnchor();
        if (!view || path.isEmpty() || !layer_can_new_smart_object_via_copy(*view, path)) {
            return QString();
        }
        return path;
    };
    commands_->setHandler(command_ids::LayerSmartObjectNewViaCopy,
                          [this, currentCopyableSmartPath]() {
                              PictureView* view = activeView();
                              const QString path = currentCopyableSmartPath();
                              if (!view || path.isEmpty()) {
                                  return;
                              }
                              const QString copy = smart_object_new_via_copy(*view, path);
                              if (copy.isEmpty()) {
                                  return;
                              }
                              refresh();
                          });
    commands_->setEnabledProvider(command_ids::LayerSmartObjectNewViaCopy,
                                  [currentCopyableSmartPath]() {
                                      return !currentCopyableSmartPath().isEmpty();
                                  });

    const auto linkedSourceFolder = [this]() -> QUrl {
        PictureView* view = activeView();
        const QString path = layerAnchor();
        if (!view || path.isEmpty()) {
            return {};
        }
        const QString id = relink_source_id(*view, path);
        if (id.isEmpty()) {
            return {};
        }
        const QString location = relink_source_location(*view, id);
        if (!location.startsWith(QStringLiteral("file:///"))) {
            return {};
        }
        const QUrl url = QUrl::fromEncoded(location.toUtf8(), QUrl::StrictMode);
        if (!url.isValid() || !url.isLocalFile()) {
            return {};
        }
        const QString file = url.toLocalFile();
        return file.isEmpty() ? QUrl() : QUrl::fromLocalFile(QFileInfo(file).absolutePath());
    };
    commands_->setHandler(command_ids::LayerSmartObjectRevealInFileManager,
                          [this, linkedSourceFolder]() {
                              const QUrl folder = linkedSourceFolder();
                              if (!folder.isValid()) {
                                  return;
                              }
                              if (runtime_.openUrl) {
                                  runtime_.openUrl(folder);
                              } else {
                                  QDesktopServices::openUrl(folder);
                              }
                          });
    commands_->setEnabledProvider(command_ids::LayerSmartObjectRevealInFileManager,
                                  [linkedSourceFolder]() {
                                      return linkedSourceFolder().isValid();
                                  });

    // Freshness needs the consent-gated inspection, so any supported link can be checked.
    const auto currentInspectableLinkedPath = [this]() -> QString {
        PictureView* view = activeView();
        const QString path = layerAnchor();
        if (!view || path.isEmpty() || !can_inspect_linked_source(*view, path)) {
            return {};
        }
        return path;
    };
    commands_->setHandler(command_ids::LayerSmartObjectUpdateModified,
                          [this, currentInspectableLinkedPath]() {
                              const QString path = currentInspectableLinkedPath();
                              if (!path.isEmpty()) {
                                  inspectSmartObjectLink(path);
                              }
                          });
    commands_->setEnabledProvider(command_ids::LayerSmartObjectUpdateModified,
                                  [currentInspectableLinkedPath]() {
                                      return !currentInspectableLinkedPath().isEmpty();
                                  });

    const auto inspectableLinkedPaths = [](PictureView* view) -> QStringList {
        if (!view || !view->has_document()) {
            return {};
        }
        QStringList paths;
        QSet<QString> seenIds;
        for (const auto& row : layers_api::rows(*view)) {
            if (!row.smartObject || !can_inspect_linked_source(*view, row.path)) {
                continue;
            }
            const QString id = relink_source_id(*view, row.path);
            if (id.isEmpty() || seenIds.contains(id)) {
                continue;
            }
            seenIds.insert(id);
            paths.push_back(row.path);
        }
        return paths;
    };
    commands_->setHandler(command_ids::LayerSmartObjectUpdateAllModified,
                          [this, inspectableLinkedPaths]() {
                              const QPointer<PictureView> view(activeView());
                              if (!view) {
                                  return;
                              }
                              const auto generation = view->document_generation();
                              for (const QString& path : inspectableLinkedPaths(view.data())) {
                                  if (!view || view.data() != activeView()
                                      || view->document_generation() != generation
                                      || inspectSmartObjectLink(path) == LinkInspection::Stop) {
                                      break;
                                  }
                              }
                          });
    commands_->setEnabledProvider(command_ids::LayerSmartObjectUpdateAllModified,
                                  [this, inspectableLinkedPaths]() {
                                      return !inspectableLinkedPaths(activeView()).isEmpty();
                                  });

    const auto currentRelinkableSmartPath = [this]() -> QString {
        PictureView* view = activeView();
        const QString path = layerAnchor();
        if (!view || !view->has_document() || path.isEmpty()
            || relink_source_id(*view, path).isEmpty()) {
            return {};
        }
        return path;
    };
    commands_->setHandler(command_ids::LayerSmartObjectRelinkToFile,
                          [this, currentRelinkableSmartPath]() {
                              const QString path = currentRelinkableSmartPath();
                              if (!path.isEmpty()) {
                                  relinkSmartObjectContents(path);
                              }
                          });
    commands_->setEnabledProvider(command_ids::LayerSmartObjectRelinkToFile,
                                  [currentRelinkableSmartPath]() {
                                      return !currentRelinkableSmartPath().isEmpty();
                                  });

    commands_->setHandler(command_ids::LayerSmartObjectsRasterize, [this]() {
        commands_->dispatch(command_ids::LayerRasterizeSmartObject);
    });
    commands_->setEnabledProvider(command_ids::LayerSmartObjectsRasterize, [this]() {
        PictureView* view = activeView();
        const QString path = layerAnchor();
        return view && !path.isEmpty() && view->layer_can_rasterize_smart_object(path);
    });

    // Layer > Smart Objects > Stack Mode: 12 checkable leaves. None clears the
    // mode; the other leaves reduce the embedded stack. A mode needs an
    // embedded payload with at least two visible frames.
    struct StackModeLeaf {
        const char* command;
        int code;
    };
    static const StackModeLeaf stackModeLeaves[] = {
        {command_ids::LayerSmartObjectsStackModeNone, 0},
        {command_ids::LayerSmartObjectsStackModeEntropy, 11},
        {command_ids::LayerSmartObjectsStackModeKurtosis, 10},
        {command_ids::LayerSmartObjectsStackModeMaximum, 1},
        {command_ids::LayerSmartObjectsStackModeMean, 3},
        {command_ids::LayerSmartObjectsStackModeMedian, 4},
        {command_ids::LayerSmartObjectsStackModeMinimum, 2},
        {command_ids::LayerSmartObjectsStackModeRange, 6},
        {command_ids::LayerSmartObjectsStackModeSkewness, 9},
        {command_ids::LayerSmartObjectsStackModeStandardDeviation, 8},
        {command_ids::LayerSmartObjectsStackModeSummation, 5},
        {command_ids::LayerSmartObjectsStackModeVariance, 7},
    };
    for (const StackModeLeaf& leaf : stackModeLeaves) {
        const QString command = QString::fromLatin1(leaf.command);
        const int code = leaf.code;
        commands_->setHandler(command, [this, code]() {
            PictureView* view = activeView();
            const QString path = layerAnchor();
            if (!view || path.isEmpty()) {
                return;
            }
            if (set_smart_object_stack_mode(*view, path, code)) {
                refresh();
            }
        });
        commands_->setEnabledProvider(command, [this, code]() {
            PictureView* view = activeView();
            const QString path = layerAnchor();
            return view && !path.isEmpty()
                && layer_can_set_smart_object_stack_mode(*view, path, code);
        });
        commands_->setCheckedProvider(command, [this, code]() {
            PictureView* view = activeView();
            const QString path = layerAnchor();
            return view && !path.isEmpty()
                && layer_smart_object_stack_mode(*view, path) == code;
        });
    }
}

bool MenuRegistrar::replaceSmartObjectContents(const QString& layerPath)
{
    PictureView* view = activeView();
    if (!view || layerPath.isEmpty()
        || !view->layer_can_replace_smart_object_contents(layerPath)) {
        return false;
    }
    const QString file = getOpenFileName(dialogParent(), tr("Replace Contents"),
                                         documentDirectory(activeFilePath()),
                                         {QStringLiteral("Photoshop (*.PSD *.PSB)")});
    if (file.isEmpty() || !view->replace_smart_object_contents(layerPath, file)) {
        return false;
    }
    return true;
}

bool MenuRegistrar::exportSmartObjectContents(const QString& layerPath)
{
    PictureView* view = activeView();
    if (!view || layerPath.isEmpty()
        || !view->layer_can_export_smart_object_contents(layerPath)) {
        return false;
    }
    QString suffix = vector_smart_object_suffix(*view, layerPath);
    QString filter = QStringLiteral("Photoshop (*.PSD)");
    if (const QString raw = raw_smart_object_suffix(*view, layerPath); !raw.isEmpty()) {
        suffix = raw;
        filter = tr("Camera Raw (*.%1)").arg(raw);
    } else if (suffix == QStringLiteral("ai")) {
        filter = tr("Illustrator (*.ai)");
    } else if (suffix == QStringLiteral("pdf")) {
        filter = tr("PDF (*.pdf)");
    } else {
        suffix = QStringLiteral("psd");
    }
    QString dest = getSaveFileName(dialogParent(), tr("Export Contents"),
                                   activeFilePath(), {filter}, nullptr);
    if (dest.isEmpty()) {
        return false;
    }
    if (QFileInfo(dest).suffix().isEmpty()) {
        dest += QLatin1Char('.') + suffix;
    }
    if (!view->export_smart_object_contents(layerPath, dest)) {
        QMessageBox::warning(dialogParent(), tr("Export Contents"),
                             tr("Could not export the smart object contents."));
        return false;
    }
    return true;
}

bool MenuRegistrar::relinkSmartObjectContents(const QString& layerPath)
{
    const QPointer<PictureView> view(activeView());
    if (!view || view->transform_session_active()) {
        return false;
    }
    const QString id = relink_source_id(*view, layerPath);
    if (id.isEmpty()) {
        return false;
    }
    const auto generation = view->document_generation();
    const auto history = view->history_index();
    const QString oldLocation = relink_source_location(*view, id);
    const QString directory = documentDirectory(activeFilePath());
    const QString source = getOpenFileName(dialogParent(), tr("Relink to File"), directory,
        {tr("Linked Artwork (*.psd *.psb *.pdf *.ai *.png *.jpg *.jpeg *.tif *.tiff)"),
         tr("All Files (*)")});
    if (source.isEmpty()) {
        return false;
    }
    if (!view || view.data() != activeView() || view->document_generation() != generation
        || view->history_index() != history || relink_source_id(*view, layerPath) != id
        || relink_source_location(*view, id) != oldLocation) {
        QMessageBox::warning(dialogParent(), tr("Relink to File"),
                             tr("The original link changed while choosing a file."));
        return false;
    }
    const QFileInfo info(source);
    const QString absolute = info.absoluteFilePath();
    const QUrl url = QUrl::fromLocalFile(absolute);
    if (url.toLocalFile() != absolute) {
        return false;
    }
    const QString fullPath = QString::fromUtf8(url.toEncoded());
    const QString relative = directory.isEmpty() ? QString() : QDir(directory).relativeFilePath(absolute);
    const QDateTime modified = info.lastModified().toUTC();
    QByteArray timestamp;
    if (modified.isValid()) {
        QDataStream data(&timestamp, QIODevice::WriteOnly);
        const QDate date = modified.date();
        const QTime time = modified.time();
        data << quint32(date.year()) << quint8(date.month()) << quint8(date.day())
             << quint8(time.hour()) << quint8(time.minute())
             << (double(time.second()) + double(time.msec()) / 1000.0);
    }
    const bool repaired = runSourceCommand(dialogParent(), *view, tr("Relink to File"),
                                            [&](PictureView& target) {
        const auto* data = reinterpret_cast<const std::uint8_t*>(timestamp.constData());
        return start_relink_source(target, id, absolute, fullPath, relative,
                                   {data, static_cast<std::size_t>(timestamp.size())});
    });
    if (!view) {
        return false;
    }
    if (repaired) {
        refresh();
    } else {
        QMessageBox::warning(dialogParent(), tr("Relink to File"),
                             tr("Could not repair the link. Choose a readable file that matches "
                                "the original format, dimensions, and page settings."));
    }
    return repaired;
}

bool MenuRegistrar::convertSmartObjectToLinked(const QString& layerPath)
{
    const QPointer<PictureView> view(activeView());
    const QString suffix = view ? linked_conversion_suffix(*view, layerPath) : QString();
    if (suffix.isEmpty()) {
        return false;
    }
    const auto generation = view->document_generation();
    const auto history = view->history_index();
    const QString filter = suffix == QLatin1String("psb")
        ? tr("Photoshop Source (*.psb)") : tr("Photoshop Source (*.psd)");
    QString destination = getSaveFileName(dialogParent(), tr("Export Source and Link"),
        documentDirectory(activeFilePath()), {filter}, nullptr, false);
    if (destination.isEmpty() || !view || view.data() != activeView()
        || view->document_generation() != generation || view->history_index() != history) {
        return false;
    }
    if (QFileInfo(destination).suffix().isEmpty()) {
        destination += QLatin1Char('.') + suffix;
    }
    const QString absolute = QFileInfo(destination).absoluteFilePath();
    const QString directory = documentDirectory(activeFilePath());
    const QString relative = directory.isEmpty() ? QString()
        : QDir(directory).relativeFilePath(absolute);
    const QUrl url = QUrl::fromLocalFile(absolute);
    if (url.toLocalFile() != absolute
        || !convert_linked_source(*view, layerPath, absolute,
                                  QString::fromUtf8(url.toEncoded()), relative)) {
        QMessageBox::warning(dialogParent(), tr("Convert to Linked"),
            tr("Could not export a linked source. Choose a new path with the source format's extension."));
        return false;
    }
    refresh();
    return true;
}

MenuRegistrar::LinkInspection MenuRegistrar::inspectSmartObjectLink(const QString& layerPath)
{
    const QPointer<PictureView> view(activeView());
    if (!view || view->transform_session_active()) {
        return LinkInspection::Stop;
    }
    const QString id = relink_source_id(*view, layerPath);
    const QString recorded = relink_source_location(*view, id);
    if (id.isEmpty() || recorded.isEmpty()) {
        return LinkInspection::Stop;
    }
    const auto generation = view->document_generation();
    const auto history = view->history_index();
    const auto current = [&] {
        return view && view.data() == activeView()
            && view->document_generation() == generation && view->history_index() == history
            && relink_source_id(*view, layerPath) == id
            && relink_source_location(*view, id) == recorded;
    };
    const auto confirm = [&](const QString& text, const QString& applyText) {
        QMessageBox box(QMessageBox::Question, tr("Linked Source"), text,
                        QMessageBox::NoButton, dialogParent());
        box.setTextFormat(Qt::PlainText);
        box.setInformativeText(recorded);
        auto* apply = box.addButton(applyText, QMessageBox::AcceptRole);
        auto* cancel = box.addButton(QMessageBox::Cancel);
        box.setDefaultButton(cancel);
        box.exec();
        return box.clickedButton() == apply;
    };
    if (!confirm(tr("Status unknown. Allow Pictura to inspect this source for this open document?"),
                 tr("Inspect Source")) || !current()) {
        return LinkInspection::Stop;
    }
    const auto status = inspect_linked_source(*view, id, recorded, generation);
    if (status >= 2) {
        QMessageBox::warning(dialogParent(), tr("Linked Source"), status == 2
            ? tr("The source is missing. The saved preview is still available.")
            : tr("The source could not be read. The saved preview is still available."));
        return current() ? LinkInspection::Continue : LinkInspection::Stop;
    }
    const QString description = status == 1
        ? tr("The saved source revision has changed. Update the linked previews?")
        : tr("The source revision is unknown. Update the linked previews anyway?");
    if (!confirm(description, tr("Update Source")) || !current()) {
        return LinkInspection::Stop;
    }
    std::optional<quint64> attempt;
    if (!runSourceCommand(dialogParent(), *view, tr("Update Linked Source"),
                          [&](PictureView& target) {
                              if (!refresh_linked_source(target, id, recorded, generation)) {
                                  return false;
                              }
                              attempt = document_job_attempt(target);
                              return true;
                          })) {
        if (!current() || (attempt && (*attempt != document_job_attempt(*view)
                || document_job_status(*view) == quint32(OperationStatus::Cancelled)))) {
            return LinkInspection::Stop;
        }
        QMessageBox::warning(dialogParent(), tr("Linked Source"),
                             tr("The source could not be updated. The saved preview is still available."));
        return current() ? LinkInspection::Continue : LinkInspection::Stop;
    }
    refresh();
    return LinkInspection::Continue;
}

void MenuRegistrar::wireSmartObjectRowMenu()
{
    if (!panels_ || !panels_->layersPanel()) {
        return;
    }
    connect(panels_->layersPanel(), &LayersPanel::smartObjectContentsRequested, this,
            [this](const QString& action, const QString& path) {
                if (action == QLatin1String("edit")) {
                    if (importSave_) {
                        importSave_->editSmartObjectContents(path);
                    }
                } else if (action == QLatin1String("replace")) {
                    replaceSmartObjectContents(path);
                } else if (action == QLatin1String("export")) {
                    exportSmartObjectContents(path);
                } else if (action == QLatin1String("relink")) {
                    relinkSmartObjectContents(path);
                }
            });
}

void MenuRegistrar::wireSmartFilterActions()
{
    // Clear Smart Filters removes every filter on the current smart-object
    // layer, recording one state. Enabled only when the current layer has one.
    const auto currentSmartFilterPath = [this]() -> QString {
        PictureView* view = activeView();
        const QString path = layerAnchor();
        if (!view || path.isEmpty() || layer_smart_filter_count(*view, path) <= 0) {
            return QString();
        }
        return path;
    };
    commands_->setHandler(command_ids::LayerSmartFiltersClear, [this, currentSmartFilterPath]() {
        if (PictureView* view = activeView()) {
            const QString path = currentSmartFilterPath();
            if (!path.isEmpty()) {
                removeSmartFilters(dialogParent(), *view, path, -1);
            }
        }
    });
    commands_->setEnabledProvider(command_ids::LayerSmartFiltersClear, [currentSmartFilterPath]() {
        return !currentSmartFilterPath().isEmpty();
    });
}

} // namespace pictura
