#pragma once

#include <QtCore/QJsonObject>
#include <QtCore/QJsonValue>
#include <QtCore/QString>
#include <QtCore/QStringList>

namespace pictura {

QString actionValueText(const QJsonValue& value);
QString actionShortJson(const QJsonObject& params);
QStringList orderedActionParamKeys(const QString& commandId, const QJsonObject& params);
QString actionParamDisplayName(const QString& commandId, const QString& key,
                               const QJsonValue& value, const QJsonObject& params);

} // namespace pictura
