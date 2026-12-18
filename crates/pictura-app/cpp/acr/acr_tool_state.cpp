#include "acr_tool_state.h"

#include <QtCore/QStringList>

#include <algorithm>
#include <cmath>

namespace pictura {

namespace {

QString num(double value)
{
    return QString::number(value, 'f', 6);
}

QStringList splitRecord(const QString& value)
{
    QStringList out = value.split(QLatin1Char(','));
    return out;
}

bool parseDouble(const QString& text, double* out)
{
    bool ok = false;
    const double value = text.toDouble(&ok);
    if (!ok || !std::isfinite(value)) {
        return false;
    }
    *out = value;
    return true;
}

} // namespace

bool AcrRawLocalEffects::isNeutral() const
{
    const auto zero = [](double v) { return std::abs(v) < 1e-9; };
    return zero(exposure) && zero(contrast) && zero(highlights) && zero(shadows)
        && zero(saturation) && zero(temperature) && zero(tint) && zero(clarity);
}

bool AcrToolState::isEmpty() const
{
    return rotation == 0 && !hasCrop && spots.isEmpty() && redEyes.isEmpty() && locals.isEmpty();
}

bool AcrToolState::hasGeometry() const
{
    return rotation != 0 || hasCrop;
}

void AcrToolState::clearGeometry()
{
    rotation = 0;
    hasCrop = false;
    cropX = 0.0;
    cropY = 0.0;
    cropWidth = 1.0;
    cropHeight = 1.0;
    cropAngle = 0.0;
}

void AcrToolState::setCrop(double x, double y, double width, double height)
{
    hasCrop = true;
    cropX = x;
    cropY = y;
    cropWidth = width;
    cropHeight = height;
}

void AcrToolState::clearCrop()
{
    hasCrop = false;
    cropWidth = 1.0;
    cropHeight = 1.0;
    cropAngle = 0.0;
}

QString AcrToolState::encode() const
{
    QStringList parts;
    if (rotation != 0) {
        parts.append(QStringLiteral("rot:%1").arg(((rotation % 4) + 4) % 4));
    }
    if (hasCrop) {
        QStringList fields;
        fields << num(cropX) << num(cropY) << num(cropWidth) << num(cropHeight)
               << num(cropAngle);
        parts.append(QStringLiteral("crop:") + fields.join(QLatin1Char(',')));
    }
    for (const AcrRawSpot& spot : spots) {
        QStringList fields;
        fields << num(spot.x) << num(spot.y) << num(spot.radius) << QString::number(spot.mode);
        parts.append(QStringLiteral("spot:") + fields.join(QLatin1Char(',')));
    }
    for (const AcrRawRedEye& eye : redEyes) {
        QStringList fields;
        fields << num(eye.x) << num(eye.y) << num(eye.width) << num(eye.height)
               << QString::number(eye.pupil, 'f', 3) << QString::number(eye.darken, 'f', 3);
        parts.append(QStringLiteral("redeye:") + fields.join(QLatin1Char(',')));
    }
    for (const AcrRawLocal& local : locals) {
        QStringList fields;
        fields << QString::number(local.kind) << num(local.feather) << num(local.radius)
               << num(local.effects.exposure) << num(local.effects.contrast)
               << num(local.effects.highlights) << num(local.effects.shadows)
               << num(local.effects.saturation) << num(local.effects.temperature)
               << num(local.effects.tint) << num(local.effects.clarity);
        for (const QPointF& point : local.points) {
            fields << QStringLiteral("%1:%2").arg(num(point.x()), num(point.y()));
        }
        parts.append(QStringLiteral("local:") + fields.join(QLatin1Char(',')));
    }
    parts.sort();
    return parts.join(QLatin1Char('|'));
}

AcrToolState AcrToolState::decode(const QByteArray& text)
{
    AcrToolState state;
    const QString all = QString::fromUtf8(text);
    for (const QString& record : all.split(QLatin1Char('|'), Qt::SkipEmptyParts)) {
        const int colon = record.indexOf(QLatin1Char(':'));
        if (colon <= 0) {
            continue;
        }
        const QString key = record.left(colon).trimmed();
        const QString value = record.mid(colon + 1);
        if (key == QStringLiteral("rot")) {
            bool ok = false;
            const int turns = value.toInt(&ok);
            if (ok) {
                state.rotation = ((turns % 4) + 4) % 4;
            }
        } else if (key == QStringLiteral("crop")) {
            const QStringList fields = splitRecord(value);
            if (fields.size() >= 5) {
                double n[5];
                bool ok = true;
                for (int i = 0; i < 5; ++i) {
                    ok = ok && parseDouble(fields[i], &n[i]);
                }
                if (ok) {
                    state.hasCrop = true;
                    state.cropX = std::clamp(n[0], 0.0, 1.0);
                    state.cropY = std::clamp(n[1], 0.0, 1.0);
                    state.cropWidth = std::clamp(n[2], 0.01, 1.0);
                    state.cropHeight = std::clamp(n[3], 0.01, 1.0);
                    state.cropAngle = std::clamp(n[4], -180.0, 180.0);
                }
            }
        } else if (key == QStringLiteral("spot")) {
            const QStringList fields = splitRecord(value);
            if (fields.size() >= 4) {
                double n[4];
                bool ok = true;
                for (int i = 0; i < 4; ++i) {
                    ok = ok && parseDouble(fields[i], &n[i]);
                }
                if (ok) {
                    AcrRawSpot spot;
                    spot.x = std::clamp(n[0], 0.0, 1.0);
                    spot.y = std::clamp(n[1], 0.0, 1.0);
                    spot.radius = std::clamp(n[2], 0.001, 0.5);
                    spot.mode = int(n[3]) == 1 ? 1 : 0;
                    state.spots.append(spot);
                }
            }
        } else if (key == QStringLiteral("redeye")) {
            const QStringList fields = splitRecord(value);
            if (fields.size() >= 6) {
                double n[6];
                bool ok = true;
                for (int i = 0; i < 6; ++i) {
                    ok = ok && parseDouble(fields[i], &n[i]);
                }
                if (ok) {
                    AcrRawRedEye eye;
                    eye.x = std::clamp(n[0], 0.0, 1.0);
                    eye.y = std::clamp(n[1], 0.0, 1.0);
                    eye.width = std::clamp(n[2], 0.001, 1.0);
                    eye.height = std::clamp(n[3], 0.001, 1.0);
                    eye.pupil = std::clamp(n[4], 0.0, 100.0);
                    eye.darken = std::clamp(n[5], 0.0, 100.0);
                    state.redEyes.append(eye);
                }
            }
        } else if (key == QStringLiteral("local")) {
            const QStringList fields = splitRecord(value);
            if (fields.size() >= 12) {
                double n[10];
                bool ok = true;
                bool kindOk = false;
                const int kind = fields[0].toInt(&kindOk);
                for (int i = 0; i < 10 && ok; ++i) {
                    ok = parseDouble(fields[i + 1], &n[i]);
                }
                if (ok && kindOk) {
                    AcrRawLocal local;
                    local.kind = std::clamp(kind, 0, 2);
                    local.feather = std::clamp(n[0], 0.0, 1.0);
                    local.radius = std::clamp(n[1], 0.001, 0.5);
                    local.effects.exposure = std::clamp(n[2], -5.0, 5.0);
                    local.effects.contrast = std::clamp(n[3], -100.0, 100.0);
                    local.effects.highlights = std::clamp(n[4], -100.0, 100.0);
                    local.effects.shadows = std::clamp(n[5], -100.0, 100.0);
                    local.effects.saturation = std::clamp(n[6], -100.0, 100.0);
                    local.effects.temperature = std::clamp(n[7], -100.0, 100.0);
                    local.effects.tint = std::clamp(n[8], -100.0, 100.0);
                    local.effects.clarity = std::clamp(n[9], -100.0, 100.0);
                    for (int i = 11; i < fields.size(); ++i) {
                        const QStringList xy = fields[i].split(QLatin1Char(':'));
                        double x = 0.0, y = 0.0;
                        if (xy.size() == 2 && parseDouble(xy[0], &x)
                            && parseDouble(xy[1], &y)) {
                            local.points.append(
                                QPointF(std::clamp(x, 0.0, 1.0), std::clamp(y, 0.0, 1.0)));
                        }
                    }
                    if (!local.points.isEmpty()) {
                        state.locals.append(local);
                    }
                }
            }
        }
    }
    return state;
}

} // namespace pictura
