// Replay executors for the type-layer, type-style, and text-dialog action
// steps. Recording lives beside each live surface; these run the same type
// bridge calls with the recorded values.

#include "menu_registrar.h"

#include "command_ids.h"
#include "commands.h"
#include "menu_registrar_internal.h"

#include "api/type_api.h"
#include "type_action_record.h"
#include "type_fonts.h"

namespace pictura {

void MenuRegistrar::wireTypeActionCommands()
{
    commands_->setExecutor(QStringLiteral("type.new.layer"), [this](const CommandParams& params) {
        PictureView* view = activeView();
        type_api::TypeSpec spec;
        if (!view || !view->has_document() || !type_action::specFromParams(params.values, spec)) {
            commands_->refuseReplay(tr("New Type Layer needs a document and recorded type settings"));
            return false;
        }
        registerTypeFont(spec.font, spec.character.font_style);
        if (type_api::commitLayer(*view, spec).isEmpty()) {
            commands_->refuseReplay(tr("The type layer could not be created"));
            return false;
        }
        refresh();
        return true;
    });
    commands_->setExecutor(QStringLiteral("type.new.mask"), [this](const CommandParams& params) {
        PictureView* view = activeView();
        type_api::TypeSpec spec;
        if (!view || !view->has_document() || !type_action::specFromParams(params.values, spec)) {
            commands_->refuseReplay(tr("Type Mask needs a document and recorded type settings"));
            return false;
        }
        registerTypeFont(spec.font, spec.character.font_style);
        const QString mode = params.values.value(QStringLiteral("mode")).toString(QStringLiteral("new"));
        if (!type_api::commitMask(*view, spec, mode)) {
            commands_->refuseReplay(tr("The type mask could not be created"));
            return false;
        }
        refresh();
        return true;
    });
    commands_->setExecutor(QStringLiteral("type.edit.layer"), [this](const CommandParams& params) {
        PictureView* view = activeView();
        const QString path = layerAnchor();
        type_api::TypeSpec spec;
        if (!view || path.isEmpty() || !view->layer_is_type(path)
            || !type_action::specFromParams(params.values, spec)) {
            commands_->refuseReplay(tr("Edit Type Layer needs a current type layer"));
            return false;
        }
        registerTypeFont(spec.font, spec.character.font_style);
        if (!type_api::updateLayer(*view, path, spec)) {
            commands_->refuseReplay(tr("The type layer could not be updated"));
            return false;
        }
        refresh();
        return true;
    });
    commands_->setExecutor(QString::fromLatin1(command_ids::TypeRasterizeTypeLayer),
                           [this](const CommandParams&) {
        PictureView* view = activeView();
        const QString path = layerAnchor();
        if (!view || path.isEmpty() || !type_api::rasterize(*view, path)) {
            commands_->refuseReplay(tr("Rasterize Type Layer needs a current type layer"));
            return false;
        }
        refresh();
        return true;
    });
    commands_->setExecutor(QStringLiteral("type.dynamic"), [this](const CommandParams& params) {
        PictureView* view = activeView();
        const QString path = layerAnchor();
        if (!view || path.isEmpty() || !view->layer_is_type(path)) {
            commands_->refuseReplay(tr("Dynamic Text needs a current type layer"));
            return false;
        }
        const type_api::DynamicSetting dynamic = type_action::dynamicFromParams(params.values);
        if (!type_api::commitDynamic(*view, path, dynamic)) {
            commands_->refuseReplay(tr("Dynamic Text could not be applied"));
            return false;
        }
        refresh();
        return true;
    });
    commands_->setExecutor(QString::fromLatin1(command_ids::TypeWarpText),
                           [this](const CommandParams& params) {
        PictureView* view = activeView();
        const QString path = layerAnchor();
        if (!view || path.isEmpty() || !view->layer_is_type(path)) {
            commands_->refuseReplay(tr("Warp Text needs a current type layer"));
            return false;
        }
        const type_api::WarpSetting warp = type_action::warpFromParams(params.values);
        type_api::WarpSession session(*view, path);
        if (!session.commit(warp)) {
            commands_->refuseReplay(tr("Warp Text could not be applied"));
            return false;
        }
        refresh();
        return true;
    });
    commands_->setExecutor(QString::fromLatin1(command_ids::TypeReplaceAllMissingFonts),
                           [this](const CommandParams&) {
        PictureView* view = activeView();
        if (!view || !view->has_document()) {
            commands_->refuseReplay(tr("Replace All Missing Fonts needs a document"));
            return false;
        }
        const QStringList missing = missingFonts(type_api::documentFonts(*view));
        if (!missing.isEmpty() && type_api::replaceFonts(*view, missing) <= 0) {
            commands_->refuseReplay(tr("No missing fonts could be replaced"));
            return false;
        }
        refresh();
        return true;
    });
    commands_->setExecutor(QStringLiteral("type.load.default.type.styles"),
                           [this](const CommandParams& params) {
        PictureView* view = activeView();
        const QString path = layerAnchor();
        if (!view || path.isEmpty() || !view->layer_is_type(path)) {
            commands_->refuseReplay(tr("Load Default Type Styles needs a current type layer"));
            return false;
        }
        QString font;
        CharacterSetting character{};
        ParagraphSetting paragraph{};
        type_api::TypeSpec spec;
        if (type_action::specFromParams(params.values, spec)) {
            font = spec.font;
            character = spec.character;
            paragraph = spec.paragraph;
        } else {
            const QString defaults = runtime_.typeDefaultsJson ? runtime_.typeDefaultsJson() : QString();
            if (!type_action::decodeDefaults(defaults, font, character, paragraph)) {
                commands_->refuseReplay(tr("No default type styles are saved"));
                return false;
            }
        }
        registerTypeFont(font, character.font_style);
        if (!type_api::loadDefaults(*view, path, font, character, paragraph)) {
            commands_->refuseReplay(tr("The default type styles could not be loaded"));
            return false;
        }
        refresh();
        return true;
    });
    commands_->setExecutor(QStringLiteral("type.apply.style"), [this](const CommandParams& params) {
        PictureView* view = activeView();
        const QString path = layerAnchor();
        if (!view || path.isEmpty() || !view->layer_is_type(path)) {
            commands_->refuseReplay(tr("Apply Type Style needs a current type layer"));
            return false;
        }
        const QString name = params.values.value(QStringLiteral("name")).toString();
        const bool paragraph = params.values.value(QStringLiteral("paragraph")).toBool();
        if (name.isEmpty() || !type_api::applyStyle(*view, path, name, paragraph)) {
            commands_->refuseReplay(tr("The type style could not be applied"));
            return false;
        }
        refresh();
        return true;
    });
    commands_->setExecutor(QStringLiteral("type.create.character.style"),
                           [this](const CommandParams& params) {
        PictureView* view = activeView();
        type_api::TypeSpec spec;
        const QString name = params.values.value(QStringLiteral("name")).toString();
        if (!view || !view->has_document() || name.isEmpty()
            || !type_action::specFromParams(params.values, spec)) {
            commands_->refuseReplay(tr("New Character Style needs a name and style settings"));
            return false;
        }
        registerTypeFont(spec.font, spec.character.font_style);
        if (!type_api::createCharacterStyle(*view, name, spec.font, spec.character)) {
            commands_->refuseReplay(tr("The character style could not be created"));
            return false;
        }
        refresh();
        return true;
    });
    commands_->setExecutor(QStringLiteral("type.edit.character.style"),
                           [this](const CommandParams& params) {
        PictureView* view = activeView();
        type_api::TypeSpec spec;
        const QString name = params.values.value(QStringLiteral("name")).toString();
        const QString newName = params.values.value(QStringLiteral("newName")).toString(name);
        if (!view || !view->has_document() || name.isEmpty()
            || !type_action::specFromParams(params.values, spec)) {
            commands_->refuseReplay(tr("Edit Character Style needs a name and style settings"));
            return false;
        }
        registerTypeFont(spec.font, spec.character.font_style);
        if (!type_api::editCharacterStyle(*view, name, newName, spec.font, spec.character)) {
            commands_->refuseReplay(tr("The character style could not be edited"));
            return false;
        }
        refresh();
        return true;
    });
    commands_->setExecutor(QStringLiteral("type.delete.character.style"),
                           [this](const CommandParams& params) {
        PictureView* view = activeView();
        const QString name = params.values.value(QStringLiteral("name")).toString();
        if (!view || !view->has_document() || name.isEmpty()
            || !type_api::deleteCharacterStyle(*view, name)) {
            commands_->refuseReplay(tr("The character style could not be deleted"));
            return false;
        }
        refresh();
        return true;
    });
    commands_->setExecutor(QStringLiteral("type.create.paragraph.style"),
                           [this](const CommandParams& params) {
        PictureView* view = activeView();
        type_api::TypeSpec spec;
        const QString name = params.values.value(QStringLiteral("name")).toString();
        if (!view || !view->has_document() || name.isEmpty()
            || !type_action::specFromParams(params.values, spec)) {
            commands_->refuseReplay(tr("New Paragraph Style needs a name and style settings"));
            return false;
        }
        registerTypeFont(spec.font, spec.character.font_style);
        if (!type_api::createParagraphStyle(*view, name, spec.font, spec.character,
                                            spec.paragraph)) {
            commands_->refuseReplay(tr("The paragraph style could not be created"));
            return false;
        }
        refresh();
        return true;
    });
    commands_->setExecutor(QStringLiteral("type.edit.paragraph.style"),
                           [this](const CommandParams& params) {
        PictureView* view = activeView();
        type_api::TypeSpec spec;
        const QString name = params.values.value(QStringLiteral("name")).toString();
        const QString newName = params.values.value(QStringLiteral("newName")).toString(name);
        if (!view || !view->has_document() || name.isEmpty()
            || !type_action::specFromParams(params.values, spec)) {
            commands_->refuseReplay(tr("Edit Paragraph Style needs a name and style settings"));
            return false;
        }
        registerTypeFont(spec.font, spec.character.font_style);
        if (!type_api::editParagraphStyle(*view, name, newName, spec.font, spec.character,
                                          spec.paragraph)) {
            commands_->refuseReplay(tr("The paragraph style could not be edited"));
            return false;
        }
        refresh();
        return true;
    });
    commands_->setExecutor(QStringLiteral("type.delete.paragraph.style"),
                           [this](const CommandParams& params) {
        PictureView* view = activeView();
        const QString name = params.values.value(QStringLiteral("name")).toString();
        if (!view || !view->has_document() || name.isEmpty()
            || !type_api::deleteParagraphStyle(*view, name)) {
            commands_->refuseReplay(tr("The paragraph style could not be deleted"));
            return false;
        }
        refresh();
        return true;
    });
    commands_->setExecutor(QString::fromLatin1(command_ids::EditFindAndReplaceText),
                           [this](const CommandParams& params) {
        PictureView* view = activeView();
        if (!view || !view->has_document()) {
            commands_->refuseReplay(tr("Find And Replace Text needs a document"));
            return false;
        }
        const QString find = params.values.value(QStringLiteral("find")).toString();
        const QString replace = params.values.value(QStringLiteral("replace")).toString();
        const bool allLayers = params.values.value(QStringLiteral("allLayers")).toBool(false);
        const bool forward = params.values.value(QStringLiteral("forward")).toBool(true);
        const bool caseSensitive =
            params.values.value(QStringLiteral("caseSensitive")).toBool(false);
        const bool wholeWord = params.values.value(QStringLiteral("wholeWord")).toBool(false);
        const QString path = layerAnchor();
        if (find.isEmpty() || (!allLayers && path.isEmpty())) {
            commands_->refuseReplay(tr("Find And Replace Text needs a find string and target layer"));
            return false;
        }
        if (type_api::replaceText(*view, path, find, replace, allLayers, forward, caseSensitive,
                                  wholeWord)
            <= 0) {
            commands_->refuseReplay(tr("Find And Replace Text found no matches"));
            return false;
        }
        refresh();
        return true;
    });
}

} // namespace pictura
