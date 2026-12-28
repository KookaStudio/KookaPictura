// Image > Adjustments and Image > Auto Tone / Auto Contrast / Auto Color:
// destructive adjustments of the active pixel layer, within the selection.


#include "menu_registrar.h"

#include "commands.h"

#include "menu_registrar_internal.h"

#include "document_registry.h"
#include "panel_host.h"
#include "tools.h"

#include "api/layers_api.h"

#include "adjustment_catalogue.h"
#include "adjustment_dialog.h"
#include "adjustment_layer_create.h"
#include "panels/channels_panel.h"
#include "panels/info_panel.h"
#include "auto_correction_options.h"
#include "preferences.h"
#include "panels/properties_panel.h"
#include "api/document_api.h"
#include "api/document_bridge.h"
#include "fill_layer_editor.h"
#include "hdr_toning_dialog.h"
#include "match_color_dialog.h"
#include "image_view.h"
#include "replace_color_dialog.h"
#include "variations_dialog.h"

#include "api/layers_bridge.h"
#include "api/filters_bridge.h"

#include <QtCore/QByteArray>
#include <QtCore/QJsonArray>

#include <utility>

namespace pictura {

namespace {

::rust::Slice<const std::uint8_t> byteSlice(const QByteArray& bytes)
{
    return {reinterpret_cast<const std::uint8_t*>(bytes.constData()),
            std::size_t(bytes.size())};
}

QByteArray blockBytes(const ::rust::Vec<std::uint8_t>& value)
{
    return QByteArray(reinterpret_cast<const char*>(value.data()), qsizetype(value.size()));
}

bool hasHueSaturationSettings(const CommandParams& params)
{
    for (const char* key : {"colorize", "hue", "saturation", "lightness"}) {
        if (params.values.contains(QString::fromLatin1(key))) {
            return true;
        }
    }
    return false;
}

bool applyHueSaturationParams(QByteArray* block, const CommandParams& params, bool cmyk)
{
    const auto set = [&](const char* key, double value) {
        *block = blockBytes(image_adjustment_set(byteSlice(*block), QString::fromLatin1(key),
                                                 value, cmyk));
        return !block->isEmpty();
    };
    const bool colorize = params.values.value(QStringLiteral("colorize")).toBool();
    if (!set("colorize", colorize ? 1.0 : 0.0)) {
        return false;
    }
    const double hue = params.values.value(QStringLiteral("hue")).toDouble(0.0);
    const double saturation = params.values.value(QStringLiteral("saturation")).toDouble(0.0);
    const double lightness = params.values.value(QStringLiteral("lightness")).toDouble(0.0);
    if (colorize) {
        return set("colorizeHue", hue) && set("colorizeSaturation", saturation)
               && set("colorizeLightness", lightness);
    }
    return set("hue", hue) && set("saturation", saturation) && set("lightness", lightness);
}

bool adjustmentLayerBlock(PictureView* view, const QString& kind, const CommandParams& params,
                          QByteArray* block)
{
    block->clear();
    if (kind == QLatin1String("gradient-map")) {
        const QString stops = params.values.value(QStringLiteral("stops")).toString();
        if (stops.isEmpty()) {
            return true;
        }
        const bool reverse = params.values.value(QStringLiteral("reverse")).toBool(false);
        const bool dither = params.values.value(QStringLiteral("dither")).toBool(false);
        *block = blockBytes(gradient_map_block(stops, 0, reverse, dither));
        return !block->isEmpty();
    }
    if (kind != QLatin1String("hue-saturation") || !hasHueSaturationSettings(params)) {
        return true;
    }
    const bool cmyk = document_api::documentMode(*view) == QLatin1String("cmyk");
    *block = blockBytes(image_adjustment_default(QStringLiteral("hue-saturation"), 0x000000u,
                                                 0xffffffu, cmyk));
    return !block->isEmpty() && applyHueSaturationParams(block, params, cmyk);
}

bool adjustmentChannelAvailable(const QString& kind, PictureView* view, PanelHost* panels)
{
    if (!adjustmentRequiresCompositeChannel(kind)) {
        return true;
    }
    auto* channels = panels ? panels->channelsPanel() : nullptr;
    return channels && channels->isCompositeChannelActive(view);
}

} // namespace

void MenuRegistrar::wireImageAdjustments()
{
    // A Smart Object takes no destructive adjustment (CS6 greys them out).
    const auto ready = [this]() {
        PictureView* view = activeView();
        return view && filter_target_ready(*view) && !filter_target_smart(*view);
    };
    const auto compositeRgb = [this]() {
        PictureView* view = activeView();
        if (!view || document_api::documentMode(*view) != QLatin1String("rgb")) {
            return true;
        }
        const ChannelsPanel* panel = panels_ ? panels_->channelsPanel() : nullptr;
        return !panel || (panel->currentRow() == 0 && panel->channelMask() == 0x7);
    };
    const QStringList compositeOnly{
        QStringLiteral("Exposure"), QStringLiteral("Vibrance"),
        QStringLiteral("Hue/Saturation"), QStringLiteral("Color Balance"),
        QStringLiteral("Black & White"), QStringLiteral("Photo Filter"),
        QStringLiteral("Channel Mixer"), QStringLiteral("Color Lookup"),
        QStringLiteral("Gradient Map"), QStringLiteral("Selective Color"),
        QStringLiteral("Light"),           QStringLiteral("Desaturate")};
    for (const AdjustmentKind& entry : adjustmentCatalogue()) {
        if (entry.image.isEmpty()) {
            continue;
        }
        const QString kind = entry.kind;
        // The Auto commands live at the top of the Image menu, not under
        // Adjustments.
        const QString id = entry.image == QLatin1String("root")
                               ? commandIdForPath({QStringLiteral("Image"), entry.title})
                               : commandIdForPath({QStringLiteral("Image"),
                                                   QStringLiteral("Adjustments"), entry.title});
        commands_->setImplemented(id, true);
        // Shadows/Highlights applies to a Smart Object as a Smart Filter.
        const bool smartCapable = adjustment_smart_capable(kind);
        const auto entryReady = [this, ready, kind, smartCapable]() {
            PictureView* view = activeView();
            const bool target = smartCapable
                ? view && filter_target_ready(*view)
                : ready();
            return target && adjustment_document_takes(*view, kind, false);
        };
        const bool needsComposite = entry.image != QLatin1String("root")
                                    && compositeOnly.contains(entry.title);
        commands_->setEnabledProvider(id, [this, entryReady, compositeRgb, needsComposite, kind]() {
            return entryReady() && (!needsComposite || compositeRgb())
                   && adjustmentChannelAvailable(kind, activeView(), panels_);
        });
        if (entry.image != QLatin1String("dialog")) {
            commands_->setHandler(id, [this, kind]() {
                PictureView* view = activeView();
                if (!view) {
                    return;
                }
                bool applied = false;
                if (kind.startsWith(QLatin1String("auto-"))) {
                    const auto prefs = loadPreferences();
                    applied = prefs.autoCorrectionSaved
                        ? image_auto_configured(*view, kind, autoCorrectionSettings(prefs))
                        : image_adjust_direct(*view, kind);
                } else {
                    applied = image_adjust_direct(*view, kind);
                }
                if (applied) {
                    refresh();
                } else {
                    reportFilterRefusal(view);
                }
            });
            continue;
        }
        // CS6 marks every dialog-opening entry with an ellipsis.
        const QString leaf = entry.title;
        commands_->setLabelProvider(id, [leaf]() { return commandDisplayText(leaf + QStringLiteral("…")); });
        commands_->setHandler(id, [this, kind, entryReady]() {
            PictureView* view = activeView();
            if (!view || !adjustmentChannelAvailable(kind, view, panels_)
                || (adjustmentRequiresCompositeChannel(kind) && filter_target_smart(*view))) {
                return;
            }
            if (!entryReady()) {
                reportFilterRefusal(view);
                return;
            }
            if (runAdjustmentDialog(dialogParent(), view, kind, tools_, imageView())) {
                refresh();
            }
        });
    }

    const QString hueSaturationId = commandIdForPath(
        {QStringLiteral("Image"), QStringLiteral("Adjustments"), QStringLiteral("Hue/Saturation")});
    commands_->setExecutor(hueSaturationId, [this](const CommandParams& params) {
        PictureView* view = activeView();
        if (!view || !view->has_document()) {
            commands_->refuseReplay(tr("Hue/Saturation needs an active document"));
            return false;
        }
        if (!filter_target_ready(*view)
            || !adjustment_document_takes(*view, QStringLiteral("hue-saturation"), false)) {
            commands_->refuseReplay(tr("Hue/Saturation is unavailable for this document"));
            return false;
        }
        const bool cmyk = document_api::documentMode(*view) == QLatin1String("cmyk");
        QByteArray block = blockBytes(image_adjustment_default(
            QStringLiteral("hue-saturation"), 0x000000u, 0xffffffu, cmyk));
        if (block.isEmpty()) {
            commands_->refuseReplay(tr("Hue/Saturation could not be prepared"));
            return false;
        }
        const bool edited = applyHueSaturationParams(&block, params, cmyk);
        if (!edited) {
            commands_->refuseReplay(tr("Hue/Saturation could not be prepared"));
            return false;
        }
        const bool applied = image_adjust_apply(*view, byteSlice(block),
                                                QStringLiteral("Hue/Saturation"));
        if (applied) {
            refresh();
        } else {
            commands_->refuseReplay(tr("Hue/Saturation could not be applied"));
        }
        return applied;
    });

    const QString channelMixerId = commandIdForPath(
        {QStringLiteral("Image"), QStringLiteral("Adjustments"), QStringLiteral("Channel Mixer")});
    commands_->setExecutor(channelMixerId, [this](const CommandParams& params) {
        PictureView* view = activeView();
        if (!view || !view->has_document()) {
            commands_->refuseReplay(tr("Channel Mixer needs an active document"));
            return false;
        }
        if (!filter_target_ready(*view)
            || !adjustment_document_takes(*view, QStringLiteral("channel-mixer"), false)) {
            commands_->refuseReplay(tr("Channel Mixer is unavailable for this document"));
            return false;
        }
        const bool cmyk = document_api::documentMode(*view) == QLatin1String("cmyk");
        QByteArray block = blockBytes(image_adjustment_default(
            QStringLiteral("channel-mixer"), 0x000000u, 0xffffffu, cmyk));
        if (block.isEmpty()) {
            commands_->refuseReplay(tr("Channel Mixer could not be prepared"));
            return false;
        }
        const auto setParam = [&](const char* key, double value) {
            block = blockBytes(image_adjustment_set(byteSlice(block), QString::fromLatin1(key),
                                                    value, cmyk));
            return !block.isEmpty();
        };
        const bool edited =
            setParam("monochrome",
                     params.values.value(QStringLiteral("monochrome")).toBool() ? 1.0 : 0.0)
            && setParam("0.red", params.values.value(QStringLiteral("red")).toDouble(0.0))
            && setParam("0.green", params.values.value(QStringLiteral("green")).toDouble(0.0))
            && setParam("0.blue", params.values.value(QStringLiteral("blue")).toDouble(0.0));
        if (!edited) {
            commands_->refuseReplay(tr("Channel Mixer could not be prepared"));
            return false;
        }
        const bool applied = image_adjust_apply(*view, byteSlice(block),
                                                QStringLiteral("Channel Mixer"));
        if (applied) {
            refresh();
        } else {
            commands_->refuseReplay(tr("Channel Mixer could not be applied"));
        }
        return applied;
    });

    const QString levelsId = commandIdForPath(
        {QStringLiteral("Image"), QStringLiteral("Adjustments"), QStringLiteral("Levels")});
    commands_->setExecutor(levelsId, [this](const CommandParams& params) {
        PictureView* view = activeView();
        if (!view || !view->has_document()) {
            commands_->refuseReplay(tr("Levels needs an active document"));
            return false;
        }
        if (!filter_target_ready(*view)
            || !adjustment_document_takes(*view, QStringLiteral("levels"), false)) {
            commands_->refuseReplay(tr("Levels is unavailable for this document"));
            return false;
        }
        const bool cmyk = document_api::documentMode(*view) == QLatin1String("cmyk");
        QByteArray block = blockBytes(image_adjustment_default(
            QStringLiteral("levels"), 0x000000u, 0xffffffu, cmyk));
        if (block.isEmpty()) {
            commands_->refuseReplay(tr("Levels could not be prepared"));
            return false;
        }
        const QString channel =
            params.values.value(QStringLiteral("channel")).toString(QStringLiteral("composite"));
        QString prefix;
        if (channel.isEmpty() || channel == QLatin1String("composite")
            || channel == QLatin1String("composite channel")) {
            prefix = QString();
        } else if (channel == QLatin1String("red")) {
            prefix = QStringLiteral("red.");
        } else if (channel == QLatin1String("green")) {
            prefix = QStringLiteral("green.");
        } else if (channel == QLatin1String("blue")) {
            prefix = QStringLiteral("blue.");
        } else {
            commands_->refuseReplay(tr("Levels channel \"%1\" is not supported").arg(channel));
            return false;
        }
        const auto setParam = [&](const QString& key, double value) {
            block = blockBytes(image_adjustment_set(byteSlice(block), key, value, cmyk));
            return !block.isEmpty();
        };
        bool edited = true;
        bool any = false;
        const std::pair<const char*, const char*> fields[] = {
            {"inputBlack", "inputBlack"},
            {"inputWhite", "inputWhite"},
            {"gamma", "gamma"},
            {"outputBlack", "outputBlack"},
            {"outputWhite", "outputWhite"},
        };
        for (const auto& [param, blockKey] : fields) {
            const QString name = QString::fromLatin1(param);
            if (!params.values.contains(name)) {
                continue;
            }
            any = true;
            edited = setParam(prefix + QString::fromLatin1(blockKey),
                              params.values.value(name).toDouble())
                && edited;
        }
        if (!any || !edited) {
            commands_->refuseReplay(tr("Levels could not be prepared"));
            return false;
        }
        const bool applied = image_adjust_apply(*view, byteSlice(block), QStringLiteral("Levels"));
        if (applied) {
            refresh();
        } else {
            commands_->refuseReplay(tr("Levels could not be applied"));
        }
        return applied;
    });

    const QString curvesId = commandIdForPath(
        {QStringLiteral("Image"), QStringLiteral("Adjustments"), QStringLiteral("Curves")});
    commands_->setExecutor(curvesId, [this](const CommandParams& params) {
        PictureView* view = activeView();
        if (!view || !view->has_document()) {
            commands_->refuseReplay(tr("Curves needs an active document"));
            return false;
        }
        if (!filter_target_ready(*view)
            || !adjustment_document_takes(*view, QStringLiteral("curves"), false)) {
            commands_->refuseReplay(tr("Curves is unavailable for this document"));
            return false;
        }
        const QString channel =
            params.values.value(QStringLiteral("channel")).toString(QStringLiteral("composite"));
        int channelIndex = 0;
        if (channel.isEmpty() || channel == QLatin1String("composite")
            || channel == QLatin1String("composite channel")) {
            channelIndex = 0;
        } else if (channel == QLatin1String("red")) {
            channelIndex = 1;
        } else if (channel == QLatin1String("green")) {
            channelIndex = 2;
        } else if (channel == QLatin1String("blue")) {
            channelIndex = 3;
        } else {
            commands_->refuseReplay(tr("Curves channel \"%1\" is not supported").arg(channel));
            return false;
        }
        const QString points = params.values.value(QStringLiteral("points")).toString();
        if (points.trimmed().isEmpty()) {
            commands_->refuseReplay(tr("Curves needs recorded points"));
            return false;
        }
        const bool cmyk = document_api::documentMode(*view) == QLatin1String("cmyk");
        const QByteArray block = blockBytes(image_adjustment_default(
            QStringLiteral("curves"), 0x000000u, 0xffffffu, cmyk));
        if (block.isEmpty()) {
            commands_->refuseReplay(tr("Curves could not be prepared"));
            return false;
        }
        const QByteArray edited =
            blockBytes(image_adjustment_set_curve(byteSlice(block), channelIndex, points));
        if (edited.isEmpty()) {
            commands_->refuseReplay(tr("Curves could not be prepared"));
            return false;
        }
        const bool applied = image_adjust_apply(*view, byteSlice(edited), QStringLiteral("Curves"));
        if (applied) {
            refresh();
        } else {
            commands_->refuseReplay(tr("Curves could not be applied"));
        }
        return applied;
    });

    const QString colorBalanceId = commandIdForPath(
        {QStringLiteral("Image"), QStringLiteral("Adjustments"), QStringLiteral("Color Balance")});
    commands_->setExecutor(colorBalanceId, [this](const CommandParams& params) {
        PictureView* view = activeView();
        if (!view || !view->has_document()) {
            commands_->refuseReplay(tr("Color Balance needs an active document"));
            return false;
        }
        if (!filter_target_ready(*view)
            || !adjustment_document_takes(*view, QStringLiteral("color-balance"), false)) {
            commands_->refuseReplay(tr("Color Balance is unavailable for this document"));
            return false;
        }
        const bool cmyk = document_api::documentMode(*view) == QLatin1String("cmyk");
        QByteArray block = blockBytes(image_adjustment_default(
            QStringLiteral("color-balance"), 0x000000u, 0xffffffu, cmyk));
        if (block.isEmpty()) {
            commands_->refuseReplay(tr("Color Balance could not be prepared"));
            return false;
        }
        const auto setParam = [&](const QString& key, double value) {
            block = blockBytes(image_adjustment_set(byteSlice(block), key, value, cmyk));
            return !block.isEmpty();
        };
        bool edited = true;
        bool any = false;
        const std::pair<const char*, const char*> bands[] = {
            {"shadows", "shadowLevels"},
            {"midtones", "midtoneLevels"},
            {"highlights", "highlightLevels"},
        };
        const char* channels[] = {"cyanRed", "magentaGreen", "yellowBlue"};
        for (const auto& [prefix, param] : bands) {
            const QString key = QString::fromLatin1(param);
            if (!params.values.contains(key)) {
                continue;
            }
            const QJsonArray levels = params.values.value(key).toArray();
            if (levels.size() != 3) {
                commands_->refuseReplay(tr("Color Balance %1 must have three values").arg(key));
                return false;
            }
            any = true;
            for (int index = 0; index < 3; ++index) {
                edited = setParam(QStringLiteral("%1.%2").arg(QLatin1String(prefix),
                                                              QLatin1String(channels[index])),
                                  levels.at(index).toDouble()) && edited;
            }
        }
        if (params.values.contains(QStringLiteral("preserveLuminosity"))) {
            any = true;
            edited = setParam(QStringLiteral("preserveLuminosity"),
                              params.values.value(QStringLiteral("preserveLuminosity")).toBool(true)
                                  ? 1.0
                                  : 0.0)
                && edited;
        }
        if (!any || !edited) {
            commands_->refuseReplay(tr("Color Balance could not be prepared"));
            return false;
        }
        const bool applied =
            image_adjust_apply(*view, byteSlice(block), QStringLiteral("Color Balance"));
        if (applied) {
            refresh();
        } else {
            commands_->refuseReplay(tr("Color Balance could not be applied"));
        }
        return applied;
    });

    const QString invertId = commandIdForPath(
        {QStringLiteral("Image"), QStringLiteral("Adjustments"), QStringLiteral("Invert")});
    commands_->setExecutor(invertId, [this](const CommandParams&) {
        PictureView* view = activeView();
        if (!view || !view->has_document()) {
            commands_->refuseReplay(tr("Invert needs an active document"));
            return false;
        }
        if (!filter_target_ready(*view)
            || !adjustment_document_takes(*view, QStringLiteral("invert"), false)) {
            commands_->refuseReplay(tr("Invert is unavailable for this document"));
            return false;
        }
        const bool applied = image_adjust_direct(*view, QStringLiteral("invert"));
        if (applied) {
            refresh();
        } else {
            commands_->refuseReplay(tr("Invert could not be applied"));
        }
        return applied;
    });

    const QString desaturateId = commandIdForPath(
        {QStringLiteral("Image"), QStringLiteral("Adjustments"), QStringLiteral("Desaturate")});
    commands_->setExecutor(desaturateId, [this](const CommandParams&) {
        PictureView* view = activeView();
        if (!view || !view->has_document()) {
            commands_->refuseReplay(tr("Desaturate needs an active document"));
            return false;
        }
        if (!filter_target_ready(*view)
            || !adjustment_document_takes(*view, QStringLiteral("desaturate"), false)) {
            commands_->refuseReplay(tr("Desaturate is unavailable for this document"));
            return false;
        }
        const bool applied = image_adjust_direct(*view, QStringLiteral("desaturate"));
        if (applied) {
            refresh();
        } else {
            commands_->refuseReplay(tr("Desaturate could not be applied"));
        }
        return applied;
    });

    // HDR Toning is a neighborhood operator, not a pointwise adjustment, so it
    // runs through the filter preview/apply path via its own dialog.
    {
        const QString leaf = QStringLiteral("HDR Toning");
        const QString id =
            commandIdForPath({QStringLiteral("Image"), QStringLiteral("Adjustments"), leaf});
        commands_->setImplemented(id, true);
        commands_->setLabelProvider(id, [leaf]() { return commandDisplayText(leaf + QStringLiteral("…")); });
        commands_->setHandler(id, [this]() {
            PictureView* view = activeView();
            if (!view) {
                return;
            }
            if (!filter_target_ready(*view)) {
                reportFilterRefusal(view);
                return;
            }
            ImageView* canvas = imageView();
            const QRect visible = canvas ? canvas->visibleDocumentRect().toAlignedRect() : QRect();
            if (HdrToningDialog::get(dialogParent(), view, visible)) {
                refresh();
            }
        });
        commands_->setEnabledProvider(id, [this, ready]() {
            return ready() && adjustment_document_takes(*activeView(), QStringLiteral("hdr-toning"), false);
        });
    }

    // Replace Color is dialog-only and non-modal, so its eyedropper can reach
    // the canvas; OK commits one "Replace Color" state.
    {
        const QString leaf = QStringLiteral("Replace Color");
        const QString id =
            commandIdForPath({QStringLiteral("Image"), QStringLiteral("Adjustments"), leaf});
        commands_->setImplemented(id, true);
        commands_->setLabelProvider(id, [leaf]() { return commandDisplayText(leaf + QStringLiteral("…")); });
        commands_->setHandler(id, [this]() {
            if (matchColorDialog_) return;
            PictureView* view = activeView();
            if (!view || !filter_target_ready(*view)) {
                if (view) {
                    reportFilterRefusal(view);
                }
                return;
            }
            if (replaceColorDialog_) {
                replaceColorDialog_->raise();
                replaceColorDialog_->activateWindow();
                return;
            }
            auto* dialog = new ReplaceColorDialog(view, tools_, imageView(), dialogParent());
            dialog->setAttribute(Qt::WA_DeleteOnClose);
            replaceColorDialog_ = dialog;
            connect(dialog, &QDialog::finished, this, [this](int result) {
                if (result == QDialog::Accepted) {
                    refresh();
                }
            });
            dialog->show();
        });
        commands_->setEnabledProvider(id, [this, ready]() {
            return !matchColorDialog_ && ready()
                && adjustment_document_takes(*activeView(), QStringLiteral("replace-color"), false);
        });
    }

    // Match Color matches the active layer's statistics to an open
    // document, one of its layers, or the loaded statistics; it is RGB-only
    // (CS6), so Grayscale documents disable the row.
    {
        const QString leaf = QStringLiteral("Match Color");
        const QString id =
            commandIdForPath({QStringLiteral("Image"), QStringLiteral("Adjustments"), leaf});
        commands_->setImplemented(id, true);
        commands_->setLabelProvider(id, [leaf]() { return commandDisplayText(leaf + QStringLiteral("…")); });
        // Color Range can rearm its sampler even when its current mode has none.
        const auto colorDialogOpen = [this] {
            return !replaceColorDialog_.isNull() || !colorRangeDialog_.isNull()
                || (!matchColorDialog_ && ((tools_ && tools_->canvasSamplerActive())
                    || (imageView() && imageView()->hasFilterPreview())));
        };
        commands_->setHandler(id, [this, colorDialogOpen]() {
            if (colorDialogOpen()) return;
            if (matchColorDialog_) {
                matchColorDialog_->raise();
                matchColorDialog_->activateWindow();
                return;
            }
            PictureView* view = activeView();
            if (!view || !filter_target_ready(*view)) {
                if (view) {
                    reportFilterRefusal(view);
                }
                return;
            }
            QList<MatchColorDialog::Source> sources;
            for (int i = 0; i < documentCount(); ++i) {
                if (viewAt(i)) {
                    sources.append({documentName(i), viewAt(i)});
                }
            }
            auto* dialog = new MatchColorDialog(view, imageView(), sources, dialogParent());
            dialog->setAttribute(Qt::WA_DeleteOnClose);
            matchColorDialog_ = dialog;
            QPointer<InfoPanel> info = panels_ ? panels_->infoPanel() : nullptr;
            if (info) {
                connect(dialog, &MatchColorDialog::previewChanged, info.data(), &InfoPanel::setColorPreview);
                info->refresh();
            }
            if (tools_) {
                tools_->setCanvasSampler([info](const QPointF& point, Qt::KeyboardModifiers) {
                    if (info) info->setCursorPosition(point);
                });
                connect(tools_, &ToolController::canvasSamplerChanging, dialog, &QDialog::reject);
                connect(tools_, &ToolController::activeToolChanged, dialog, &QDialog::reject);
            }
            connect(documents_, &DocumentRegistry::activeDocumentChanged, dialog,
                    [this, dialog, view, canvas = imageView()] {
                if (activeView() != view || imageView() != canvas) dialog->reject();
            });
            connect(documents_, &DocumentRegistry::aboutToRemoveDocument, dialog,
                    [this, dialog](int index) { dialog->documentClosing(viewAt(index)); });
            connect(dialog, &QDialog::finished, this, [this, dialog, info] {
                matchColorDialog_.clear();
                disconnect(documents_, nullptr, dialog, nullptr);
                if (tools_) {
                    disconnect(tools_, nullptr, dialog, nullptr);
                    tools_->setCanvasSampler({});
                }
                if (info) info->setColorPreview({}, {});
                refresh();
            });
            dialog->show();
            refresh();
        });
        commands_->setEnabledProvider(id, [this, compositeRgb, colorDialogOpen]() {
            if (colorDialogOpen()) return false;
            PictureView* view = activeView();
            return view && filter_target_ready(*view) && !filter_target_smart(*view)
                && adjustment_document_takes(*view, QStringLiteral("match-color"), false)
                && document_api::documentMode(*view) == QStringLiteral("rgb")
                && compositeRgb();
        });
    }

    // Variations is dialog-only and 8-bit only: the dialog previews the
    // thumbnail-grid approximation on the canvas and OK commits one
    // "Variations" state (or a Smart Filter on a Smart Object).
    {
        const QString leaf = QStringLiteral("Variations");
        const QString id =
            commandIdForPath({QStringLiteral("Image"), QStringLiteral("Adjustments"), leaf});
        commands_->setImplemented(id, true);
        commands_->setLabelProvider(id, [leaf]() { return commandDisplayText(leaf + QStringLiteral("…")); });
        commands_->setHandler(id, [this]() {
            PictureView* view = activeView();
            if (!view || !filter_target_ready(*view)) {
                if (view) {
                    reportFilterRefusal(view);
                }
                return;
            }
            VariationsDialog dialog(view, imageView(), dialogParent());
            if (runDialog(dialog, dialogParent()) == QDialog::Accepted) {
                refresh();
            }
        });
        commands_->setEnabledProvider(id, [this]() {
            PictureView* view = activeView();
            return view && filter_target_ready(*view)
                && adjustment_document_takes(*view, QStringLiteral("variations"), false);
        });
    }
}

// Layer > New Adjustment Layer: one entry per CS6 kind over the active
// document. Each runs the New Layer dialog before creating the layer, as CS6
// does; the Adjustments panel creates directly unless Alt-clicked.
void MenuRegistrar::wireLayerAdjustments()
{
    const auto ready = [this]() {
        return activeView() && activeView()->has_document();
    };
    for (const AdjustmentKind& entry : adjustmentCatalogue()) {
        if (entry.fill || !entry.layer) {
            continue;
        }
        const QString leaf = entry.title;
        const QString id = commandIdForPath(
            {QStringLiteral("Layer"), QStringLiteral("New Adjustment Layer"), leaf});
        const QString kind = entry.kind;
        commands_->setImplemented(id, true);
        if (entry.layerEllipsis) {
            commands_->setLabelProvider(id, [leaf]() { return commandDisplayText(leaf + QStringLiteral("…")); });
        }
        commands_->setHandler(id, [this, id, kind]() {
            PictureView* view = activeView();
            if (!view || !adjustmentChannelAvailable(kind, view, panels_)) {
                return;
            }
            AdjustmentLayerCreation created;
            if (createAdjustmentLayer(kind, dialogParent(), true,
                                      [this]() { return activeView(); }, &created)) {
                CommandParams command;
                command.values.insert(QStringLiteral("kind"), created.kind);
                command.values.insert(QStringLiteral("name"), created.name);
                command.values.insert(QStringLiteral("color"), created.color);
                command.values.insert(QStringLiteral("blend"), created.blend);
                command.values.insert(QStringLiteral("opacity"), created.opacity);
                command.values.insert(QStringLiteral("clipping"), created.clipping);
                commands_->recordCommand(id, command);
                refresh();
            }
        });
        commands_->setExecutor(id, [this, kind](const CommandParams& params) {
            PictureView* view = activeView();
            if (!view || !view->has_document()) {
                commands_->refuseReplay(tr("The adjustment layer needs an active document"));
                return false;
            }
            QByteArray block;
            if (!adjustmentLayerBlock(view, kind, params, &block)) {
                commands_->refuseReplay(tr("The adjustment layer could not be prepared"));
                return false;
            }
            const bool applied =
                params.values.isEmpty()
                    ? view->add_adjustment(params.values.value(QStringLiteral("kind"))
                                               .toString(kind))
                    : add_adjustment_layer(
                          *view,
                          params.values.value(QStringLiteral("kind")).toString(kind),
                          params.values.value(QStringLiteral("name")).toString(),
                          params.values.value(QStringLiteral("color")).toInt(0),
                          params.values.value(QStringLiteral("blend"))
                              .toString(QStringLiteral("norm")),
                          params.values.value(QStringLiteral("opacity")).toInt(255),
                          params.values.value(QStringLiteral("clipping")).toBool(false),
                          byteSlice(block));
            if (!applied) {
                commands_->refuseReplay(tr("The adjustment layer could not be created"));
                return false;
            }
            refresh();
            return true;
        });
        commands_->setEnabledProvider(id, [this, ready, kind]() {
            return ready() && adjustment_document_takes(*activeView(), kind, true)
                && adjustmentChannelAvailable(kind, activeView(), panels_);
        });
    }
    commands_->setExecutor(QStringLiteral("layer.new.adjustment"), [this](const CommandParams& params) {
        PictureView* view = activeView();
        const QString kind = params.values.value(QStringLiteral("kind")).toString();
        if (!view || !view->has_document() || kind.isEmpty()) {
            commands_->refuseReplay(tr("The adjustment layer needs an active document and kind"));
            return false;
        }
        QByteArray block;
        if (!adjustmentLayerBlock(view, kind, params, &block)) {
            commands_->refuseReplay(tr("The adjustment layer could not be prepared"));
            return false;
        }
        const bool applied =
            add_adjustment_layer(
                *view, kind, params.values.value(QStringLiteral("name")).toString(),
                params.values.value(QStringLiteral("color")).toInt(0),
                params.values.value(QStringLiteral("blend")).toString(QStringLiteral("norm")),
                params.values.value(QStringLiteral("opacity")).toInt(255),
                params.values.value(QStringLiteral("clipping")).toBool(false),
                byteSlice(block));
        if (!applied) {
            commands_->refuseReplay(tr("The adjustment layer could not be created"));
            return false;
        }
        refresh();
        return true;
    });
}

// Layer > Layer Content Options opens the active fill/adjustment layer's
// Properties page. It is enabled only for a layer carrying an adjustment block,
// which covers both adjustment and fill layers.
void MenuRegistrar::wireLayerContentOptions()
{
    const auto currentAdjustmentPath = [this]() -> QString {
        PictureView* view = activeView();
        const QString path = layerAnchor();
        if (!view || path.isEmpty()) {
            return QString();
        }
        const auto row = pictura::layers_api::rowForPath(*view, path);
        return row.hasAdjustment ? path : QString();
    };
    const QString id = QString::fromLatin1(command_ids::LayerContentOptions);
    commands_->setImplemented(id, true);
    commands_->setHandler(id, [this, currentAdjustmentPath]() {
        const QString path = currentAdjustmentPath();
        if (path.isEmpty()) {
            return;
        }
        PictureView* view = activeView();
        if (view && layer_is_editable_fill(*view, path)) {
            openFillLayerEditor(*view, path, dialogParent());
            return;
        }
        panels_->setPanelVisible(QStringLiteral("propertiesPanel"), true);
        if (panels_->propertiesPanel()) {
            panels_->propertiesPanel()->refresh();
        }
    });
    commands_->setEnabledProvider(
        id, [currentAdjustmentPath]() { return !currentAdjustmentPath().isEmpty(); });
}

} // namespace pictura
