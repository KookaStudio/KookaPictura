#pragma once

#include <QtCore/QByteArray>
#include <QtCore/QJsonObject>
#include <QtCore/QString>
#include <QtGui/QImage>

#include <functional>

namespace pictura::visual_assets {

struct SvgSource
{
    QByteArray bytes;
    QByteArray digest;
};

void load();
QString assetPath(const QString& relativePath);
const QJsonObject& iconBindings();
const QJsonObject& cursorBindings();
QString iconPath(const QString& id, bool light = false);
QString quotedStylesheetPath(const QString& id, bool light = false);
SvgSource svgSource(const QString& path);
QString rasterCachePath(const SvgSource& source, const QByteArray& variant);
bool publishImage(const QString& path, const QImage& image, const std::function<void()>& beforeCommit = {});
QImage cachedImage(const SvgSource& source, const QSize& pixelSize, const QByteArray& variant,
                   const std::function<QImage()>& render);

} // namespace pictura::visual_assets
