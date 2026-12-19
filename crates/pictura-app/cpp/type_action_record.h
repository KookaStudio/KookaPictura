#pragma once

#include <QtCore/QJsonObject>
#include <QtCore/QString>

#include "api/type_api.h"

namespace pictura {

class CommandRegistry;
class PictureView;
struct ToolServices;

namespace type_action {

QJsonObject specParams(const type_api::TypeSpec& spec, const QJsonObject& extra = {});
bool specFromParams(const QJsonObject& params, type_api::TypeSpec& spec);
QJsonObject warpParams(const type_api::WarpSetting& warp);
type_api::WarpSetting warpFromParams(const QJsonObject& params);
QJsonObject dynamicParams(const type_api::DynamicSetting& dynamic);
type_api::DynamicSetting dynamicFromParams(const QJsonObject& params);

QString encodeDefaults(const type_api::TypeSpec& spec);
bool decodeDefaults(const QString& encoded, QString& font, CharacterSetting& character,
                    ParagraphSetting& paragraph);

void recordSpec(CommandRegistry* registry, const char* id, const type_api::TypeSpec& spec,
                const QJsonObject& extra = {});
void recordSpec(ToolServices& services, const char* id, const type_api::TypeSpec& spec,
                const QJsonObject& extra = {});
bool updateLayer(CommandRegistry* registry, PictureView& view, const QString& path,
                 const type_api::TypeSpec& spec);
bool updateLayer(ToolServices& services, PictureView& view, const QString& path,
                 const type_api::TypeSpec& spec);

} // namespace type_action
} // namespace pictura
