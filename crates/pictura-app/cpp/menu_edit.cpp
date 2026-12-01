#include "menu_registrar.h"
#include <QtCore/QCoreApplication>

#include "commands.h"
#include <QtGui/QKeyEvent>

#include "menu_registrar_internal.h"

#include "document_registry.h"
#include "panel_host.h"
#include "panels/layers_panel.h"
#include "tools.h"

#include "api/filters_bridge.h"
#include "api/layers_bridge.h"
#include "api/paint_bridge.h"
#include "api/selection_bridge.h"
#include "api/transform_bridge.h"
#include "preset_store.h"
#include "api/engine_bridge.h"
#include "api/type_api.h"

#include "fill_dialog.h"
#include "find_replace_dialog.h"
#include "frame_place.h"
#include "stroke_dialog.h"
#include "fade_dialog.h"

#include "api/history_api.h"
#include "document_command.h"
#include "dialogs.h"
#include "memory_refusal.h"
#include "text_input.h"


#include <QtCore/QJsonArray>
#include <QtCore/QMimeData>
#include <QtCore/QPointer>
#include <QtGui/QClipboard>
#include <QtGui/QGuiApplication>
#include <QtGui/QImage>
#include <QtWidgets/QApplication>
#include <QtWidgets/QDialog>
#include <QtWidgets/QDialogButtonBox>
#include <QtWidgets/QMessageBox>
#include <QtWidgets/QInputDialog>
#include <QtWidgets/QRadioButton>
#include <QtWidgets/QVBoxLayout>

#include <algorithm>
#include <cstddef>
#include <cstdint>

namespace pictura {

namespace {

bool systemClipboardHasImage()
{
    const QMimeData* data = QGuiApplication::clipboard()->mimeData();
    return data && data->hasImage();
}

const QString kPdfClipboard = QStringLiteral("application/pdf");

bool systemClipboardHasPdf()
{
    const QMimeData* mime = QGuiApplication::clipboard()->mimeData();
    return mime && mime->hasFormat(kPdfClipboard);
}

enum class PdfPasteAs { SmartObject, Pixels, Paths, ShapeLayer };

bool choosePdfPaste(QWidget* parent, bool editable, PdfPasteAs& choice)
{
    QDialog dialog(parent);
    dialog.setObjectName(QStringLiteral("vectorPasteAs"));
    dialog.setWindowTitle(QObject::tr("Paste As"));
    auto* layout = new QVBoxLayout(&dialog);
    const auto addChoice = [&](const QString& label, const QString& name, bool available) {
        auto* choice = new QRadioButton(label, &dialog);
        choice->setObjectName(name);
        choice->setEnabled(available);
        layout->addWidget(choice);
        return choice;
    };
    auto* smartObject = addChoice(QObject::tr("Smart Object"), QStringLiteral("vectorPasteSmart"),
                                  true);
    auto* pixels = addChoice(QObject::tr("Pixels"), QStringLiteral("vectorPastePixels"), true);
    auto* paths = addChoice(QObject::tr("Paths"), QStringLiteral("vectorPastePaths"), editable);
    addChoice(QObject::tr("Shape Layer"), QStringLiteral("vectorPasteShape"), editable);
    smartObject->setChecked(true);
    auto* buttons = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel, &dialog);
    QObject::connect(buttons, &QDialogButtonBox::accepted, &dialog, &QDialog::accept);
    QObject::connect(buttons, &QDialogButtonBox::rejected, &dialog, &QDialog::reject);
    layout->addWidget(buttons);
    if (runDialog(dialog, parent) != QDialog::Accepted) {
        return false;
    }
    choice = smartObject->isChecked() ? PdfPasteAs::SmartObject
        : pixels->isChecked()         ? PdfPasteAs::Pixels
        : paths->isChecked()          ? PdfPasteAs::Paths
                                      : PdfPasteAs::ShapeLayer;
    return true;
}

} // namespace

// Put the bridge clipboard on the system clipboard so other applications can
// paste it. The bridge copy keeps its document position and selection coverage,
// which the system image cannot carry.
void MenuRegistrar::exportClipboard()
{
    int width = 0;
    int height = 0;
    const ::rust::Vec<std::uint8_t> rgba = clipboard_export(width, height);
    if (width <= 0 || height <= 0) {
        return;
    }
    const QImage image =
        QImage(rgba.data(), width, height, width * 4, QImage::Format_RGBA8888).copy();
    clipboardSetting_ = true;
    QGuiApplication::clipboard()->setImage(image);
    clipboardSetting_ = false;
    clipboardMirrored_ = true;
    clipboardExported_ = true;
}

// Before a paste: when another application has taken the system clipboard since
// our last copy, its image replaces the bridge copy (placed at the canvas
// origin). Without an image there the bridge copy stays.
void MenuRegistrar::importSystemClipboard()
{
    if (clipboardMirrored_) {
        return;
    }
    const QImage image = QGuiApplication::clipboard()->image();
    if (image.isNull()) {
        return;
    }
    const QImage rgba = image.convertToFormat(QImage::Format_RGBA8888);
    const auto* bits = rgba.constBits();
    const std::size_t size = std::size_t(rgba.width()) * rgba.height() * 4;
    if (rgba.bytesPerLine() == rgba.width() * 4
        && clipboard_import(rgba.width(), rgba.height(),
                            ::rust::Slice<const std::uint8_t>(bits, size))) {
        clipboardMirrored_ = true;
    }
}

// Edit clipboard. Copy/Cut/Clear act on the Layers panel's current layer; a
// paste lands above it and becomes the current layer. The clipboard is shared by
// every open document and mirrored to the system clipboard; each mutating
// command records one state in the bridge, and a refusal records nothing.
void MenuRegistrar::registerEditHandlers()
{
    // The canvas zoom keys keep working behind a running dialog.
    setDialogNavigationKeys([window = QPointer<MenuRegistrar>(this)](QKeyEvent* event) {
        const Qt::KeyboardModifiers mods = event->modifiers() & ~Qt::KeypadModifier;
        if (!window || !(mods & Qt::ControlModifier) || (mods & Qt::AltModifier)) {
            return false;
        }
        const char* id = nullptr;
        switch (event->key()) {
        case Qt::Key_Plus:
        case Qt::Key_Equal:
            id = command_ids::ViewZoomIn;
            break;
        case Qt::Key_Minus:
        case Qt::Key_Underscore:
            id = command_ids::ViewZoomOut;
            break;
        case Qt::Key_0:
            id = command_ids::ViewFitOnScreen;
            break;
        case Qt::Key_1:
            id = command_ids::ViewActualPixels;
            break;
        default:
            return false;
        }
        window->commands()->dispatch(QLatin1String(id));
        return true;
    });
    setDialogCanvasSampling([window = QPointer<MenuRegistrar>(this)]() {
        return window && window->tools_ && window->tools_->canvasSamplerActive();
    });
    setDialogCanvasBrush([window = QPointer<MenuRegistrar>(this)]() {
        return window && window->tools_ && window->tools_->canvasBrushActive();
    });
    setDialogCanvasToolHosts(
        [window = QPointer<MenuRegistrar>(this)]() -> ToolController* {
            return window ? window->tools_ : nullptr;
        },
        [window = QPointer<MenuRegistrar>(this)]() -> ImageView* {
            return window ? window->imageView() : nullptr;
        });
    // ponytail: a platform that reports our own write asynchronously drops the
    // mirror, so the next paste re-imports our export and Paste in Place loses
    // the source position (it lands at the origin).
    connect(QGuiApplication::clipboard(), &QClipboard::dataChanged, this, [this]() {
        if (!clipboardSetting_) {
            clipboardMirrored_ = false;
            clipboardExported_ = false;
        }
    });

    const auto currentPath = [this]() {
        return layerAnchor();
    };
    const auto layerCommand = [this, currentPath](const auto& run) {
        PictureView* view = activeView();
        const QString path = currentPath();
        if (view && !path.isEmpty() && run(*view, path)) {
            refresh();
        }
    };
    commands_->setHandler(command_ids::EditCopy, [this, layerCommand]() {
        layerCommand([this](PictureView& view, const QString& path) {
            const bool copied = clipboard_copy(view, path, false);
            if (copied) {
                exportClipboard();
            }
            return copied;
        });
    });
    commands_->setHandler(command_ids::EditCut, [this, layerCommand]() {
        layerCommand([this](PictureView& view, const QString& path) {
            const bool cut = clipboard_cut(view, path);
            if (cut) {
                exportClipboard();
            }
            return cut;
        });
    });
    commands_->setHandler(command_ids::EditClear, [layerCommand]() {
        layerCommand(
            [](PictureView& view, const QString& path) { return clipboard_clear(view, path); });
    });
    commands_->setHandler(command_ids::EditCopyMerged, [this]() {
        if (PictureView* view = activeView(); view && clipboard_copy(*view, QString(), true)) {
            exportClipboard();
            refresh();
        }
    });

    // A plain paste and Paste in Place land at the clip's own position in the
    // bridge; Paste Into centres on the selection and Paste Outside on what the
    // canvas shows.
    const auto paste = [this, currentPath](PasteKind kind) {
        PictureView* view = activeView();
        if (!view || !view->has_document()) {
            return;
        }
        importSystemClipboard();
        QPointF centre(view->document_width() / 2.0, view->document_height() / 2.0);
        if (ImageView* canvas = imageView()) {
            centre = canvas->widgetToImage(QPointF(canvas->width() / 2.0, canvas->height() / 2.0));
        }
        const QString created =
            clipboard_paste(*view, currentPath(), kind, centre.x(), centre.y());
        if (!created.isEmpty()) {
            refresh();
            selectLayerPath(created);
        }
    };
    commands_->setHandler(command_ids::EditPaste, [this, paste]() {
        const QMimeData* data = QGuiApplication::clipboard()->mimeData();
        if (!data || !data->hasFormat(kPdfClipboard)) {
            paste(PasteKind::Plain);
            return;
        }
        const QPointer<PictureView> view(activeView());
        if (!view || !view->has_document() || view->transform_session_active()) {
            return;
        }
        const auto generation = view->document_generation();
        const QByteArray bytes = data->data(kPdfClipboard);
        const bool editable = pdfArtworkPathCount(bytes) > 0;
        PdfPasteAs choice = PdfPasteAs::SmartObject;
        if (!view || view.data() != activeView() || view->document_generation() != generation
            || !choosePdfPaste(dialogParent(), editable, choice) || !view
            || view.data() != activeView() || view->document_generation() != generation) {
            return;
        }
        const auto bridgeBytes = ::rust::Slice<const std::uint8_t>(
            reinterpret_cast<const std::uint8_t*>(bytes.constData()), std::size_t(bytes.size()));
        if (choice == PdfPasteAs::Paths) {
            if (paste_pdf_work_path(*view, bridgeBytes)) {
                refresh();
            } else {
                QMessageBox::warning(dialogParent(), tr("Paste As"),
                                     tr("Could not paste the artwork as paths."));
            }
            return;
        }
        if (choice == PdfPasteAs::ShapeLayer) {
            const QColor foreground = tools_ ? tools_->foreground() : QColor(Qt::black);
            const QString created = paste_pdf_shape_layer(*view, bridgeBytes, foreground.rgba());
            if (!created.isEmpty()) {
                refresh();
                selectLayerPath(created);
            } else {
                QMessageBox::warning(dialogParent(), tr("Paste As"),
                                     tr("Could not paste the artwork as a shape layer."));
            }
            return;
        }
        QString error;
        const QString path =
            importPdfArtwork(*view, bytes, tr("Pasted Artwork.pdf"),
                             choice == PdfPasteAs::SmartObject, 1, 2, QStringLiteral("Paste"), error);
        if (!path.isEmpty()) {
            refresh();
            selectLayerPath(path);
        } else if (!error.isEmpty()) {
            QMessageBox::warning(dialogParent(), tr("Paste As"), error);
        }
    });
    commands_->setHandler(command_ids::EditPasteInPlace, [paste]() { paste(PasteKind::InPlace); });
    commands_->setHandler(command_ids::EditPasteInto, [paste]() { paste(PasteKind::Into); });
    commands_->setHandler(command_ids::EditPasteOutside, [paste]() { paste(PasteKind::Outside); });

    const QString defineBrush = QStringLiteral("edit.define.brush.preset");
    commands_->setEnabledProvider(defineBrush, [this] {
        const auto* view = activeView();
        return view && selection_brush_valid(*view);
    });
    commands_->setHandler(defineBrush, [this] {
        const QPointer<PictureView> view(activeView());
        if (!view || !selection_brush_valid(*view)) {
            return;
        }
        const auto generation = view->document_generation();
        const auto selection = view->selection_revision();
        const auto content = selection_pattern_revision(*view);
        const QString path = view->active_layer_path();
        QInputDialog dialog(dialogParent());
        dialog.setObjectName(QStringLiteral("defineBrushPresetDialog"));
        dialog.setWindowTitle(tr("Define Brush Preset"));
        dialog.setLabelText(tr("Name:"));
        dialog.setTextValue(tr("Sampled Brush"));
        if (runDialog(dialog, dialogParent()) != QDialog::Accepted) {
            return;
        }
        if (!view || view.data() != activeView() || view->document_generation() != generation
            || view->selection_revision() != selection || selection_pattern_revision(*view) != content
            || view->active_layer_path() != path) {
            QMessageBox::warning(dialogParent(), tr("Define Brush Preset"),
                                 tr("The document or selection changed. Try again."));
            return;
        }
        const auto encoded = selection_brush_preset(*view, dialog.textValue());
        if (encoded.empty()) {
            const QString name = dialog.textValue().trimmed();
            if (edit_refused_for_memory()) {
                QMessageBox::warning(dialogParent(), tr("Define Brush Preset"),
                                     tr("Not enough memory to create the brush."));
            } else if (name.isEmpty()) {
                QMessageBox::warning(dialogParent(), tr("Define Brush Preset"),
                                     tr("Enter a name for the brush preset."));
            } else {
                QMessageBox::warning(dialogParent(), tr("Define Brush Preset"),
                                     tr("The selection contains no dark pixels. Select an area "
                                        "with dark content to define a brush."));
            }
            return;
        }
        const QByteArray bytes(reinterpret_cast<const char*>(encoded.data()), qsizetype(encoded.size()));
        const auto result = readPresetLibrary(PresetType::Brushes, QStringLiteral("kpset"), bytes);
        QString error;
        if (!result.ok || result.rows.isEmpty()
            || !PresetStore::current().append(PresetType::Brushes, result.rows, &error)) {
            QMessageBox::warning(dialogParent(), tr("Define Brush Preset"),
                                 error.isEmpty() ? tr("Could not save the brush preset.") : error);
        }
    });

    commands_->setEnabledProvider(QStringLiteral("edit.define.custom.shape"), [this] {
        PictureView* view = activeView();
        return view && custom_shape_can_define(*view);
    });
    commands_->setHandler(QStringLiteral("edit.define.custom.shape"), [this] {
        const QPointer<PictureView> view(activeView());
        if (!view || !custom_shape_can_define(*view)) return;
        const auto snapshot = custom_shape_preset(*view, QStringLiteral("snapshot"));
        if (snapshot.empty()) {
            QMessageBox::warning(dialogParent(), tr("Define Custom Shape"),
                tr("The selected path has unsupported fill or geometry and cannot be defined as a shape."));
            return;
        }
        QInputDialog dialog(dialogParent());
        dialog.setObjectName(QStringLiteral("defineCustomShapeDialog"));
        dialog.setWindowTitle(tr("Define Custom Shape"));
        dialog.setLabelText(tr("Name:"));
        dialog.setTextValue(tr("Custom Shape"));
        if (runDialog(dialog, dialogParent()) != QDialog::Accepted) return;
        if (!view || view.data() != activeView()) return;
        const auto current = custom_shape_preset(*view, QStringLiteral("snapshot"));
        if (current.size() != snapshot.size() || !std::equal(current.begin(), current.end(), snapshot.begin())) {
            QMessageBox::warning(dialogParent(), tr("Define Custom Shape"), tr("The selected path changed. Try again."));
            return;
        }
        const auto encoded = custom_shape_preset(*view, dialog.textValue());
        const QByteArray bytes(reinterpret_cast<const char*>(encoded.data()), qsizetype(encoded.size()));
        const auto result = readPresetLibrary(PresetType::CustomShapes, QStringLiteral("kpset"), bytes);
        QString error;
        if (!result.ok || result.rows.isEmpty()
            || !PresetStore::current().append(PresetType::CustomShapes, result.rows, &error)) {
            QMessageBox::warning(dialogParent(), tr("Define Custom Shape"),
                error.isEmpty() ? tr("Could not save the shape. Enter a name and try again.") : error);
        }
    });

    commands_->setHandler(QStringLiteral("edit.define.pattern"), [this]() {
        const QPointer<PictureView> view(activeView());
        if (!view || !view->has_document()) return;
        const auto generation = view->document_generation();
        const auto selection = view->selection_revision();
        const auto canvas = view->canvas_revision();
        const auto content = selection_pattern_revision(*view);
        if (!selection_pattern_valid(*view)) {
            QMessageBox::warning(dialogParent(), tr("Define Pattern"),
                                 tr("Select a nonempty, hard rectangular area first."));
            return;
        }
        QInputDialog dialog(dialogParent());
        dialog.setObjectName(QStringLiteral("definePatternDialog"));
        dialog.setWindowTitle(tr("Define Pattern"));
        dialog.setLabelText(tr("Name:"));
        dialog.setTextValue(tr("Pattern"));
        if (runDialog(dialog, dialogParent()) != QDialog::Accepted) return;
        if (!view || view.data() != activeView() || view->document_generation() != generation
            || view->selection_revision() != selection || view->canvas_revision() != canvas
            || selection_pattern_revision(*view) != content) {
            QMessageBox::warning(dialogParent(), tr("Define Pattern"),
                                 tr("The document or selection changed. Try again."));
            return;
        }
        const auto encoded = selection_pattern_preset(*view, dialog.textValue());
        if (encoded.empty() && edit_refused_for_memory()) {
            const auto limit = memoryLimitRefusal();
            QMessageBox::warning(
                dialogParent(), tr("Define Pattern"),
                limit ? tr("Could not create the pattern: Kooka Pictura's Memory Usage limit (%1 % "
                           "of memory, %2) is reached. Make a smaller selection, or raise Memory "
                           "Usage in Edit > Preferences > Performance, then try again.")
                            .arg(limit->percent)
                            .arg(limit->ceiling)
                      : tr("Not enough memory to create the pattern."));
            return;
        }
        const QByteArray bytes(reinterpret_cast<const char*>(encoded.data()), qsizetype(encoded.size()));
        const auto result = readPresetLibrary(PresetType::Patterns, QStringLiteral("kpset"), bytes);
        QString error;
        if (!result.ok || result.rows.isEmpty()
            || !PresetStore::current().append(PresetType::Patterns, result.rows, &error)) {
            QMessageBox::warning(dialogParent(), tr("Define Pattern"),
                                 error.isEmpty() ? tr("Could not save the pattern.") : error);
        }
    });

    // Edit > Fill… fills the active pixel layer (within the selection) through
    // the fill engine. The dialog's contents, mode, opacity, and Preserve
    // Transparency drive one "Fill" state.
    commands_->setHandler(command_ids::EditFill, [this, currentPath]() {
        PictureView* view = activeView();
        if (!view || !view->has_document() || !tools_ || currentPath().isEmpty()
            || tools_->transformPending()) {
            return;
        }
        FillDialog dialog(tools_->foreground(), tools_->background(), dialogParent());
        if (runDialog(dialog, dialogParent()) != QDialog::Accepted) {
            return;
        }
        const bool pattern = dialog.isPatternFill();
        const bool history = dialog.isHistoryFill();
        const QColor color = dialog.fillColor();
        const int patternIndex = pattern ? dialog.selectedPatternIndex() : -1;
        const int argb = pattern ? 0 : int(color.rgba());
        QByteArray patternBytes;
        if (pattern) {
            const QByteArray selected = dialog.selectedPatternBytes();
            const auto* data = reinterpret_cast<const std::uint8_t*>(selected.constData());
            const auto snapshot = pattern_preset_snapshot(::rust::Slice<const std::uint8_t>(data, size_t(selected.size())));
            patternBytes = QByteArray(reinterpret_cast<const char*>(snapshot.data()), qsizetype(snapshot.size()));
        }
        const int script = pattern ? dialog.script() : 0;
        // A large document's fill runs as a job behind a progress window (#1300).
        const bool filled = runDocumentCommand(dialogParent(), *view, tr("Fill"), [&] {
            if (history) {
                edit_fill_history(*view, dialog.blendMode(), dialog.opacity(),
                                  dialog.preserveTransparency());
            } else if (pattern) {
                const auto* data = reinterpret_cast<const std::uint8_t*>(patternBytes.constData());
                edit_fill_preset(*view, ::rust::Slice<const std::uint8_t>(data, size_t(patternBytes.size())),
                                 script, dialog.blendMode(), dialog.opacity(), dialog.preserveTransparency());
            } else {
                edit_fill(*view, uint32_t(argb), -1, dialog.blendMode(), dialog.opacity(),
                          dialog.preserveTransparency());
            }
        });
        if (filled) {
            refresh();
            CommandParams command;
            command.values.insert(QStringLiteral("contents"),
                                  history   ? QStringLiteral("history")
                                  : pattern ? QStringLiteral("pattern")
                                            : QStringLiteral("color"));
            command.values.insert(QStringLiteral("color"),
                                  static_cast<double>(uint32_t(argb)));
            command.values.insert(QStringLiteral("pattern"), patternIndex);
            if (pattern) {
                command.values.insert(QStringLiteral("patternSnapshot"), QString::fromLatin1(patternBytes.toBase64()));
                command.values.insert(QStringLiteral("patternScript"), script);
            }
            command.values.insert(QStringLiteral("mode"), dialog.blendMode());
            command.values.insert(QStringLiteral("opacity"), dialog.opacity());
            command.values.insert(QStringLiteral("preserveTransparency"),
                                  dialog.preserveTransparency());
            commands_->recordCommand(command_ids::EditFill, command);
        } else if (edit_refused_for_memory()) {
            showStatus(fillMemoryRefusalMessage(), 6000);
        }
    });
    commands_->setExecutor(command_ids::EditFill, [this](const CommandParams& params) {
        PictureView* view = activeView();
        const QString path = layerAnchor();
        const bool channelActive = view && view->has_document() && channels_active_index(*view) >= 0;
        if (!view || !view->has_document() || (!channelActive && path.isEmpty())) {
            return false;
        }
        const QString contents = params.values.value(QStringLiteral("contents")).toString();
        if (contents == QLatin1String("history")) {
            const bool applied = edit_fill_history(
                *view, params.values.value(QStringLiteral("mode")).toString(QStringLiteral("normal")),
                params.values.value(QStringLiteral("opacity")).toInt(100),
                params.values.value(QStringLiteral("preserveTransparency")).toBool());
            if (applied) refresh();
            return applied;
        }
        const auto snapshotValue = params.values.value(QStringLiteral("patternSnapshot"));
        if (snapshotValue.isString()) {
            const QByteArray bytes = QByteArray::fromBase64(snapshotValue.toString().toLatin1());
            const auto* data = reinterpret_cast<const std::uint8_t*>(bytes.constData());
            const bool applied = edit_fill_preset(*view, ::rust::Slice<const std::uint8_t>(data, size_t(bytes.size())),
                params.values.value(QStringLiteral("patternScript")).toInt(),
                params.values.value(QStringLiteral("mode")).toString(QStringLiteral("normal")),
                params.values.value(QStringLiteral("opacity")).toInt(100),
                params.values.value(QStringLiteral("preserveTransparency")).toBool());
            if (applied) refresh();
            return applied;
        }
        uint32_t argb = uint32_t(params.values.value(QStringLiteral("color")).toDouble());
        if (contents == QLatin1String("white")) {
            argb = 0xFFFFFFFFu;
        } else if (contents == QLatin1String("black")) {
            argb = 0xFF000000u;
        } else if (contents == QLatin1String("gray") || contents == QLatin1String("50% gray")) {
            argb = 0xFF808080u;
        } else if (contents == QLatin1String("foreground")
                   || contents == QLatin1String("foregroundColor")) {
            argb = uint32_t((tools_ ? tools_->foreground() : QColor(Qt::black)).rgba());
        } else if (contents == QLatin1String("background")
                   || contents == QLatin1String("backgroundColor")) {
            argb = uint32_t((tools_ ? tools_->background() : QColor(Qt::white)).rgba());
        }
        const bool wholeLayer =
            params.values.value(QStringLiteral("wholeLayer")).toBool(false);
        const bool applied = wholeLayer
            ? edit_fill_whole_layer(
                  *view, argb,
                  params.values.value(QStringLiteral("pattern")).toInt(-1),
                  params.values.value(QStringLiteral("mode")).toString(QStringLiteral("normal")),
                  params.values.value(QStringLiteral("opacity")).toInt(100),
                  params.values.value(QStringLiteral("preserveTransparency")).toBool())
            : edit_fill(
                  *view, argb,
                  params.values.value(QStringLiteral("pattern")).toInt(-1),
                  params.values.value(QStringLiteral("mode")).toString(QStringLiteral("normal")),
                  params.values.value(QStringLiteral("opacity")).toInt(100),
                  params.values.value(QStringLiteral("preserveTransparency")).toBool());
        if (applied) {
            refresh();
        }
        return applied;
    });

    // Edit > Stroke… outlines the active selection on the active pixel layer
    // through the stroke engine. Width, colour, location, mode, and opacity
    // drive one "Stroke" state.
    commands_->setHandler(command_ids::EditStroke, [this, currentPath]() {
        PictureView* view = activeView();
        if (!view || !view->has_document() || !view->has_selection()
            || currentPath().isEmpty() || (tools_ && tools_->transformPending())) {
            return;
        }
        StrokeDialog dialog(tools_ ? tools_->foreground() : QColor(Qt::black), dialogParent());
        if (runDialog(dialog, dialogParent()) != QDialog::Accepted) {
            return;
        }
        const int argb = int(dialog.strokeColor().rgba());
        const bool stroked = runDocumentCommand(dialogParent(), *view, tr("Stroke"), [&] {
            edit_stroke(*view, uint32_t(argb), dialog.strokeWidth(), dialog.location(),
                        dialog.blendMode(), dialog.opacity());
        });
        if (stroked) {
            refresh();
        } else if (edit_refused_for_memory()) {
            showStatus(fillMemoryRefusalMessage(), 6000);
        }
    });

    // Edit > Fade… changes the opacity and blend mode of the last destructive
    // filter, adjustment, or paint/erase without re-running it. The record is
    // dropped by the next edit, so the entry is enabled only while it exists.
    commands_->setImplemented(command_ids::EditFade, true);
    commands_->setHandler(command_ids::EditFade, [this]() {
        PictureView* view = activeView();
        if (!view || !fade_available(*view)) {
            return;
        }
        FadeDialog dialog(*view, dialogParent());
        if (runDialog(dialog, dialogParent()) != QDialog::Accepted) {
            return;
        }
        if (dialog.apply()) {
            refresh();
        } else {
            showStatus(tr("Could not apply Fade."), 6000);
        }
    });
    commands_->setEnabledProvider(command_ids::EditFade, [this]() {
        PictureView* view = activeView();
        return view && view->has_document() && fade_available(*view);
    });
    commands_->setLabelProvider(command_ids::EditFade, [this]() {
        PictureView* view = activeView();
        if (!view) {
            return QCoreApplication::translate("PicturaCommands", "Fade…");
        }
        const QString name = fade_name(*view);
        return name.isEmpty() ? QCoreApplication::translate("PicturaCommands", "Fade…")
                              : QCoreApplication::translate("PicturaCommands", "Fade %1…").arg(name);
    });

    // Purge drops our copy and, if the system clipboard still holds our export,
    // that too; another application's clipboard is left alone.
    commands_->setHandler(command_ids::EditPurgeClipboard, [this]() {
        clipboard_purge();
        if (clipboardExported_) {
            clipboardSetting_ = true;
            QGuiApplication::clipboard()->clear();
            clipboardSetting_ = false;
        }
        clipboardMirrored_ = false;
        clipboardExported_ = false;
        refresh();
    });

    const auto hasDocument = [this]() { return activeView() && activeView()->has_document(); };
    const auto hasContents = []() { return clipboard_has_contents() || systemClipboardHasImage(); };
    for (const char* id : {command_ids::EditCut, command_ids::EditCopy, command_ids::EditClear}) {
        commands_->setEnabledProvider(
            id, [hasDocument, currentPath]() { return hasDocument() && !currentPath().isEmpty(); });
    }
    commands_->setEnabledProvider(command_ids::EditCopyMerged, hasDocument);
    commands_->setEnabledProvider(command_ids::EditPaste, [hasDocument, hasContents]() {
        return hasDocument() && (hasContents() || systemClipboardHasPdf());
    });
    commands_->setEnabledProvider(command_ids::EditPasteInPlace, [hasDocument, hasContents]() {
        return hasDocument() && hasContents();
    });
    for (const char* id : {command_ids::EditPasteInto, command_ids::EditPasteOutside}) {
        commands_->setEnabledProvider(id, [this, hasDocument, hasContents]() {
            return hasDocument() && hasContents() && activeView()->has_selection();
        });
    }
    commands_->setEnabledProvider(command_ids::EditPurgeClipboard,
                                  []() { return clipboard_has_contents(); });

    // Purge Undo drops the undo stack; Purge Histories drops the named restore
    // points; Purge All does both (and the clipboard, as CS6's All does).
    const auto purgeView = [this](auto run) {
        PictureView* view = activeView();
        if (view && view->has_document() && run(*view)) {
            refresh();
        }
    };
    commands_->setHandler(command_ids::EditPurgeUndo,
                          [purgeView]() { purgeView([](PictureView& v) { return history_api::purgeUndo(v); }); });
    commands_->setHandler(command_ids::EditPurgeHistories, [purgeView]() {
        purgeView([](PictureView& v) { return history_api::purgeHistories(v); });
    });
    commands_->setHandler(command_ids::EditPurgeAll, [this, purgeView]() {
        purgeView([](PictureView& v) { return history_api::purgeAll(v); });
        clipboard_purge();
        if (clipboardExported_) {
            clipboardSetting_ = true;
            QGuiApplication::clipboard()->clear();
            clipboardSetting_ = false;
        }
        clipboardMirrored_ = false;
        clipboardExported_ = false;
        refresh();
    });
    const auto purgeEnabled = [this]() {
        return activeView() && activeView()->has_document();
    };
    for (const char* id :
         {command_ids::EditPurgeUndo, command_ids::EditPurgeHistories, command_ids::EditPurgeAll}) {
        commands_->setEnabledProvider(id, purgeEnabled);
    }
    commands_->setEnabledProvider(command_ids::EditFill, [hasDocument, currentPath]() {
        return hasDocument() && !currentPath().isEmpty();
    });
    commands_->setEnabledProvider(command_ids::EditStroke, [this, hasDocument, currentPath]() {
        return hasDocument() && activeView()->has_selection() && !currentPath().isEmpty();
    });

    const QString findReplace = commandIdForPath(
        {QStringLiteral("Edit"), QStringLiteral("Find And Replace Text…")});
    commands_->setImplemented(findReplace, true);
    const auto canFindReplace = [this, hasDocument]() {
        const TextSession* session = tools_ ? tools_->textSession() : nullptr;
        PictureView* view = activeView();
        return hasDocument() && view && !(session && session->textActive())
            && !(tools_ && tools_->transformPending())
            && type_api::hasTypeLayers(*view) && type_api::layersEditable(*view);
    };
    commands_->setEnabledProvider(findReplace, canFindReplace);
    commands_->setHandler(findReplace, [this, canFindReplace, findReplace]() {
        if (!canFindReplace()) {
            return;
        }
        PictureView* view = activeView();
        const QString path = layerAnchor();
        const bool currentIsType = !path.isEmpty() && view->layer_is_type(path);
        auto* dialog = new FindReplaceDialog(currentIsType, dialogParent());
        dialog->setAttribute(Qt::WA_DeleteOnClose);
        const QPointer<PictureView> guard(view);
        connect(dialog, &FindReplaceDialog::replaceAllRequested, dialog,
                [this, dialog, guard, path, canFindReplace, findReplace]() {
                    if (!guard || activeView() != guard.data() || !canFindReplace()) {
                        return;
                    }
                    const QString find = dialog->findText();
                    const QString replace = dialog->replaceText();
                    const bool allLayers = dialog->searchAllLayers();
                    const bool forward = dialog->forward();
                    const bool caseSensitive = dialog->caseSensitive();
                    const bool wholeWord = dialog->wholeWordOnly();
                    const int changed = type_api::replaceText(
                        *guard, path, find, replace, allLayers, forward, caseSensitive, wholeWord);
                    if (changed > 0) {
                        QJsonObject command;
                        command.insert(QStringLiteral("find"), find);
                        command.insert(QStringLiteral("replace"), replace);
                        command.insert(QStringLiteral("allLayers"), allLayers);
                        command.insert(QStringLiteral("forward"), forward);
                        command.insert(QStringLiteral("caseSensitive"), caseSensitive);
                        command.insert(QStringLiteral("wholeWord"), wholeWord);
                        commands_->recordCommand(findReplace, CommandParams{command});
                        refresh();
                    }
                });
        dialog->open();
    });
}

bool MenuRegistrar::handleDeleteKey()
{
    TextSession* session = tools_ ? tools_->textSession() : nullptr;
    if (session && session->textActive()) {
        return false;
    }
    if (isTextInput(QApplication::focusWidget())) {
        return false;
    }
    // An active lasso trace, a selected slice, or a selected path component
    // owns the key.
    if (tools_ && tools_->handleDeletePoint()) {
        return true;
    }
    // The mask edit target owns the key: with a pixel selection, Delete fills
    // that selection's area of the mask with the background colour (as a
    // background-colour fill does); with no selection it removes the mask (no
    // apply, no confirmation), ahead of the pixel-selection and layer branches.
    if (panels_->layersPanel() && panels_->layersPanel()->maskEditing()) {
        PictureView* view = activeView();
        if (view && view->has_selection() && tools_) {
            const QColor background = tools_->background();
            edit_fill(*view, uint32_t(background.rgba()), -1, QStringLiteral("normal"), 100,
                      false);
        } else {
            panels_->layersPanel()->deleteActiveMask();
        }
        refresh();
        return true;
    }
    PictureView* view = activeView();
    if (view && view->has_selection()) {
        commands_->dispatch(QLatin1String(command_ids::EditClear));
        return true;
    }
    if (panels_->layersPanel()) {
        panels_->layersPanel()->deleteSelection();
        return true;
    }
    return false;
}

void MenuRegistrar::wireToolCommands()
{
    commands_->setExecutor(QStringLiteral("tool.gradient"), [this](const CommandParams& params) {
        PictureView* view = activeView();
        if (!view || !view->has_document()) {
            return false;
        }
        const quint32 foreground =
            static_cast<quint32>(params.values.value(QStringLiteral("foreground")).toDouble());
        const quint32 background =
            static_cast<quint32>(params.values.value(QStringLiteral("background")).toDouble());
        const bool applied = draw_gradient(
            *view, params.values.value(QStringLiteral("preset")).toInt(0),
            params.values.value(QStringLiteral("stops")).toString(), foreground, background,
            params.values.value(QStringLiteral("style")).toInt(0),
            params.values.value(QStringLiteral("mode")).toString(QStringLiteral("normal")),
            params.values.value(QStringLiteral("opacity")).toInt(100),
            params.values.value(QStringLiteral("reverse")).toBool(false),
            params.values.value(QStringLiteral("dither")).toBool(false),
            params.values.value(QStringLiteral("transparency")).toBool(true),
            params.values.value(QStringLiteral("x0")).toDouble(0.0),
            params.values.value(QStringLiteral("y0")).toDouble(0.0),
            params.values.value(QStringLiteral("x1")).toDouble(0.0),
            params.values.value(QStringLiteral("y1")).toDouble(0.0));
        if (applied) {
            refresh();
        }
        return applied;
    });
    commands_->setExecutor(QStringLiteral("tool.paintBucket"), [this](const CommandParams& params) {
        PictureView* view = activeView();
        if (!view || !view->has_document()) {
            return false;
        }
        const int x = params.values.value(QStringLiteral("x")).toInt();
        const int y = params.values.value(QStringLiteral("y")).toInt();
        const QString mode =
            params.values.value(QStringLiteral("mode")).toString(QStringLiteral("normal"));
        const int opacity = params.values.value(QStringLiteral("opacity")).toInt(100);
        const int tolerance = params.values.value(QStringLiteral("tolerance")).toInt(32);
        const bool antialias = params.values.value(QStringLiteral("antialias")).toBool(true);
        const bool contiguous = params.values.value(QStringLiteral("contiguous")).toBool(true);
        const bool allLayers = params.values.value(QStringLiteral("allLayers")).toBool(false);
        const QString presetText =
            params.values.value(QStringLiteral("patternPreset")).toString();
        bool applied = false;
        if (!presetText.isEmpty()) {
            const QByteArray preset = QByteArray::fromBase64(presetText.toLatin1());
            const auto* data = reinterpret_cast<const std::uint8_t*>(preset.constData());
            applied = bucket_fill_preset(
                *view, x, y, ::rust::Slice<const std::uint8_t>(data, size_t(preset.size())), mode,
                opacity, tolerance, antialias, contiguous, allLayers);
        } else {
            const quint32 foreground =
                static_cast<quint32>(params.values.value(QStringLiteral("foreground")).toDouble());
            applied = bucket_fill_at(
                *view, x, y, foreground,
                params.values.value(QStringLiteral("pattern")).toInt(0), mode, opacity, tolerance,
                antialias, contiguous, allLayers);
        }
        if (applied) {
            refresh();
        }
        return applied;
    });
    commands_->setExecutor(QStringLiteral("tool.magicEraser"), [this](const CommandParams& params) {
        PictureView* view = activeView();
        if (!view || !view->has_document()) {
            return false;
        }
        const bool applied = magic_erase_at(
            *view, params.values.value(QStringLiteral("x")).toInt(),
            params.values.value(QStringLiteral("y")).toInt(),
            params.values.value(QStringLiteral("tolerance")).toInt(32),
            params.values.value(QStringLiteral("antialias")).toBool(true),
            params.values.value(QStringLiteral("contiguous")).toBool(true),
            params.values.value(QStringLiteral("sampleAllLayers")).toBool(false),
            params.values.value(QStringLiteral("opacity")).toInt(100),
            static_cast<quint32>(
                params.values.value(QStringLiteral("background")).toDouble()));
        if (applied) {
            refresh();
        }
        return applied;
    });
    commands_->setExecutor(QStringLiteral("tool.move"), [this](const CommandParams& params) {
        PictureView* view = activeView();
        if (!view || !view->has_document()) {
            return false;
        }
        const QString path = params.values.value(QStringLiteral("layerPath")).toString();
        if (!path.isEmpty()) {
            view->set_active_layer(path);
        }
        if (!view->begin_move_preview()) {
            return false;
        }
        if (params.values.value(QStringLiteral("duplicate")).toBool()
            && !view->begin_move_duplicate()) {
            view->end_move_preview();
            return false;
        }
        const bool moved =
            view->commit_move(params.values.value(QStringLiteral("dx")).toInt(),
                              params.values.value(QStringLiteral("dy")).toInt());
        if (!moved) {
            view->end_move_preview();
            return false;
        }
        refresh();
        return true;
    });
    commands_->setExecutor(QStringLiteral("tool.marquee"), [this](const CommandParams& params) {
        PictureView* view = activeView();
        if (!view || !view->has_document()) {
            return false;
        }
        const int shape = params.values.value(QStringLiteral("shape")).toInt(0);
        const int x = params.values.value(QStringLiteral("x")).toInt();
        const int y = params.values.value(QStringLiteral("y")).toInt();
        const int width = params.values.value(QStringLiteral("width")).toInt();
        const int height = params.values.value(QStringLiteral("height")).toInt();
        const QString mode =
            params.values.value(QStringLiteral("mode")).toString(QStringLiteral("new"));
        const double feather = params.values.value(QStringLiteral("feather")).toDouble(0.0);
        const bool antialias = params.values.value(QStringLiteral("antialias")).toBool(true);
        const bool applied =
            shape == 1
                ? selection_select_ellipse_aa(*view, x, y, width, height, mode, feather, antialias)
                : view->select_rect(x, y, width, height, mode, feather);
        if (applied) {
            refresh();
        }
        return applied;
    });
    commands_->setExecutor(QStringLiteral("tool.lasso"), [this](const CommandParams& params) {
        PictureView* view = activeView();
        if (!view || !view->has_document()) {
            return false;
        }
        const QString mode =
            params.values.value(QStringLiteral("mode")).toString(QStringLiteral("new"));
        if (!view->begin_lasso(mode)) {
            return false;
        }
        const QJsonArray points = params.values.value(QStringLiteral("points")).toArray();
        for (const QJsonValue& value : points) {
            const QJsonArray point = value.toArray();
            view->lasso_add_point(point.at(0).toInt(), point.at(1).toInt());
        }
        const double feather = params.values.value(QStringLiteral("feather")).toDouble(0.0);
        const bool antialias = params.values.value(QStringLiteral("antialias")).toBool(true);
        const bool applied = selection_end_lasso_aa(*view, feather, antialias);
        if (!applied) {
            view->cancel_lasso();
            return false;
        }
        refresh();
        return true;
    });
    commands_->setExecutor(QStringLiteral("tool.magicWand"), [this](const CommandParams& params) {
        PictureView* view = activeView();
        if (!view || !view->has_document()) {
            return false;
        }
        const bool applied = selection_magic_wand_aa(
            *view, params.values.value(QStringLiteral("x")).toInt(),
            params.values.value(QStringLiteral("y")).toInt(),
            params.values.value(QStringLiteral("tolerance")).toInt(32),
            params.values.value(QStringLiteral("contiguous")).toBool(true),
            params.values.value(QStringLiteral("mode")).toString(QStringLiteral("new")),
            params.values.value(QStringLiteral("antialias")).toBool(true));
        if (applied) {
            refresh();
        }
        return applied;
    });
    commands_->setExecutor(QStringLiteral("tool.quickSelection"), [this](const CommandParams& params) {
        PictureView* view = activeView();
        if (!view || !view->has_document() || !quick_select_begin(*view)) {
            return false;
        }
        QString mode = params.values.value(QStringLiteral("mode")).toString(QStringLiteral("new"));
        const int tolerance = params.values.value(QStringLiteral("tolerance")).toInt(32);
        bool committed = false;
        const QJsonArray points = params.values.value(QStringLiteral("points")).toArray();
        for (const QJsonValue& value : points) {
            const QJsonArray point = value.toArray();
            if (!quick_select_preview(*view, point.at(0).toInt(), point.at(1).toInt(), tolerance,
                                      mode, committed)) {
                continue;
            }
            committed = true;
            if (mode == QLatin1String("new")) {
                mode = QStringLiteral("add");
            }
        }
        if (!committed || !quick_select_commit(*view)) {
            quick_select_cancel(*view);
            return false;
        }
        refresh();
        return true;
    });
    commands_->setExecutor(QStringLiteral("tool.perspectiveCrop"), [this](const CommandParams& params) {
        PictureView* view = activeView();
        if (!view || !view->has_document()) {
            return false;
        }
        const QJsonArray values = params.values.value(QStringLiteral("corners")).toArray();
        if (values.size() != 8) {
            return false;
        }
        double corners[8];
        for (int i = 0; i < 8; ++i) {
            corners[i] = values.at(i).toDouble();
        }
        const bool applied = perspective_crop_commit_sized(
            *view, ::rust::Slice<const double>(corners, 8),
            params.values.value(QStringLiteral("outWidth")).toInt(0),
            params.values.value(QStringLiteral("outHeight")).toInt(0));
        if (applied) {
            refresh();
        }
        return applied;
    });
    commands_->setExecutor(QStringLiteral("tool.spotHealing"), [this](const CommandParams& params) {
        PictureView* view = activeView();
        if (!view || !view->has_document()) {
            return false;
        }
        if (!healing_begin(*view, params.values.value(QStringLiteral("size")).toInt(20),
                           params.values.value(QStringLiteral("hardness")).toInt(50))) {
            return false;
        }
        const QJsonArray points = params.values.value(QStringLiteral("points")).toArray();
        for (const QJsonValue& value : points) {
            const QJsonArray point = value.toArray();
            healing_dab(*view, point.at(0).toDouble(), point.at(1).toDouble());
        }
        const bool applied = healing_commit(
            *view, params.values.value(QStringLiteral("spotType")).toInt(0), false, 0, 0, false);
        if (!applied) {
            healing_cancel(*view);
            return false;
        }
        refresh();
        return true;
    });
    commands_->setExecutor(QStringLiteral("tool.healing"), [this](const CommandParams& params) {
        PictureView* view = activeView();
        if (!view || !view->has_document()) {
            return false;
        }
        if (!healing_begin(*view, params.values.value(QStringLiteral("size")).toInt(20),
                           params.values.value(QStringLiteral("hardness")).toInt(50))) {
            return false;
        }
        const QJsonArray points = params.values.value(QStringLiteral("points")).toArray();
        for (const QJsonValue& value : points) {
            const QJsonArray point = value.toArray();
            healing_dab(*view, point.at(0).toDouble(), point.at(1).toDouble());
        }
        const bool applied = healing_commit_transformed(
            *view, params.values.value(QStringLiteral("offsetX")).toInt(),
            params.values.value(QStringLiteral("offsetY")).toInt(),
            params.values.value(QStringLiteral("anchorX")).toDouble(),
            params.values.value(QStringLiteral("anchorY")).toDouble(),
            params.values.value(QStringLiteral("scaleX")).toDouble(1.0),
            params.values.value(QStringLiteral("scaleY")).toDouble(1.0),
            params.values.value(QStringLiteral("angle")).toDouble(0.0));
        if (!applied) {
            healing_cancel(*view);
            return false;
        }
        refresh();
        return true;
    });
    commands_->setExecutor(QStringLiteral("tool.patch"), [this](const CommandParams& params) {
        PictureView* view = activeView();
        if (!view || !view->has_document()) {
            return false;
        }
        const bool applied = patch_selection(
            *view, params.values.value(QStringLiteral("dx")).toInt(),
            params.values.value(QStringLiteral("dy")).toInt(),
            params.values.value(QStringLiteral("contentAware")).toBool(false),
            params.values.value(QStringLiteral("destination")).toBool(false),
            params.values.value(QStringLiteral("transparent")).toBool(false));
        if (applied) {
            refresh();
        }
        return applied;
    });
    commands_->setExecutor(QStringLiteral("tool.contentAwareMove"), [this](const CommandParams& params) {
        PictureView* view = activeView();
        if (!view || !view->has_document()) {
            return false;
        }
        const bool applied = content_aware_move(
            *view, params.values.value(QStringLiteral("dx")).toInt(),
            params.values.value(QStringLiteral("dy")).toInt(),
            params.values.value(QStringLiteral("extend")).toBool(false),
            params.values.value(QStringLiteral("adaptation")).toInt(2));
        if (applied) {
            refresh();
        }
        return applied;
    });
    commands_->setExecutor(QStringLiteral("tool.redEye"), [this](const CommandParams& params) {
        PictureView* view = activeView();
        if (!view || !view->has_document()) {
            return false;
        }
        const bool applied = red_eye(
            *view, params.values.value(QStringLiteral("x")).toInt(),
            params.values.value(QStringLiteral("y")).toInt(),
            params.values.value(QStringLiteral("width")).toInt(),
            params.values.value(QStringLiteral("height")).toInt(),
            params.values.value(QStringLiteral("pupil")).toInt(50),
            params.values.value(QStringLiteral("darken")).toInt(50));
        if (applied) {
            refresh();
        }
        return applied;
    });
}

// Edit > Undo/Redo/Step. While the active tool holds a modal session (the Crop
// straighten steps) the session is undone first; otherwise the document history.
void MenuRegistrar::wireEditHistory()
{
    commands_->setHandler(command_ids::EditUndo, [this]() {
        if (tools_ && tools_->toolUndo()) {
            refresh();
            return;
        }
        PictureView* view = activeView();
        if (!view) {
            return;
        }
        const bool undo = history_api::canUndo(*view);
        if (!(undo ? history_api::undo(*view) : history_api::redo(*view))) {
            reportMemoryRefusal(dialogParent(), undo ? tr("undo") : tr("redo"));
        }
    });
    commands_->setEnabledProvider(command_ids::EditUndo, [this]() {
        PictureView* view = activeView();
        return (tools_ && tools_->canToolUndo())
            || (view && (history_api::canUndo(*view) || history_api::canRedo(*view)));
    });
    commands_->setLabelProvider(command_ids::EditUndo, [this]() {
        if (tools_ && tools_->canToolUndo()) {
            return QCoreApplication::translate("PicturaCommands", "Undo");
        }
        PictureView* view = activeView();
        if (!view) {
            return QCoreApplication::translate("PicturaCommands", "Undo");
        }
        if (history_api::canUndo(*view)) {
            const int index = history_api::index(*view);
            return QCoreApplication::translate("PicturaCommands", "Undo %1")
                .arg(commandDisplayText(history_api::label(*view, index)));
        }
        if (history_api::canRedo(*view)) {
            const int index = history_api::index(*view) + 1;
            return QCoreApplication::translate("PicturaCommands", "Redo %1")
                .arg(commandDisplayText(history_api::label(*view, index)));
        }
        return QCoreApplication::translate("PicturaCommands", "Undo");
    });

    commands_->setHandler(command_ids::EditRedo, [this]() {
        if (tools_ && tools_->toolRedo()) {
            refresh();
            return;
        }
        if (PictureView* view = activeView(); view && !history_api::redo(*view)) {
            reportMemoryRefusal(dialogParent(), tr("redo"));
        }
    });
    commands_->setEnabledProvider(command_ids::EditRedo, [this]() {
        return (tools_ && tools_->canToolRedo())
            || (activeView() && history_api::canRedo(*activeView()));
    });

    commands_->setHandler(command_ids::EditStepBackward, [this]() {
        if (PictureView* view = activeView(); view && !history_api::undo(*view)) {
            reportMemoryRefusal(dialogParent(), tr("undo"));
        }
    });
    commands_->setEnabledProvider(command_ids::EditStepBackward,
                                  [this]() { return activeView() && history_api::canUndo(*activeView()); });

    commands_->setHandler(command_ids::EditStepForward, [this]() {
        if (PictureView* view = activeView(); view && !history_api::redo(*view)) {
            reportMemoryRefusal(dialogParent(), tr("redo"));
        }
    });
    commands_->setEnabledProvider(command_ids::EditStepForward,
                                  [this]() { return activeView() && history_api::canRedo(*activeView()); });
}

} // namespace pictura
