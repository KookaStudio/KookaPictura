#include "acr_tool_state.h"

#include <QtCore/QStringList>

#include <algorithm>
#include <cmath>

namespace pictura
{

namespace
{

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

    double parameter(const QString& text)
    {
        double value = 0;
        return parseDouble(text, &value) ? value : 0;
    }

    QList<QPointF> pathPoints(const QStringList& fields)
    {
        QList<QPointF> points;
        for (const auto& field : fields) {
            const auto pair = field.split(QLatin1Char(':'));
            double x, y;
            if (pair.size() == 2 && parseDouble(pair[0], &x) && parseDouble(pair[1], &y))
                points.append(QPointF(std::clamp(x, 0.0, 1.0), std::clamp(y, 0.0, 1.0)));
        }
        return points;
    }

} // namespace

bool AcrRawLocalEffects::isNeutral() const
{
    const auto zero = [](double v) { return std::abs(v) < 1e-9; };
    return zero(exposure) && zero(contrast) && zero(highlights) && zero(shadows) && zero(saturation)
        && zero(temperature) && zero(tint) && zero(clarity);
}

bool AcrToolState::isEmpty() const
{
    return !flipX && !flipY && rotation == 0 && !hasCrop && spots.isEmpty() && redEyes.isEmpty()
        && locals.isEmpty();
}

bool AcrToolState::hasGeometry() const
{
    return flipX || flipY || rotation != 0 || hasCrop;
}

void AcrToolState::clearGeometry()
{
    flipX = flipY = false;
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
    if (flipX)
        parts << QStringLiteral("flip:x");
    if (flipY)
        parts << QStringLiteral("flip:y");
    if (rotation != 0) {
        parts.append(QStringLiteral("rot:%1").arg(((rotation % 4) + 4) % 4));
    }
    if (hasCrop) {
        QStringList fields;
        fields << num(cropX) << num(cropY) << num(cropWidth) << num(cropHeight) << num(cropAngle);
        parts.append(QStringLiteral("crop:") + fields.join(QLatin1Char(',')));
    }
    for (const AcrRawSpot& spot : spots) {
        QStringList fields;
        fields << num(spot.x) << num(spot.y) << num(spot.radius) << QString::number(spot.mode);
        QString record = QStringLiteral("spot:") + fields.join(QLatin1Char(','));
        fields.clear();
        fields << num(spot.sourceX) << num(spot.sourceY) << num(spot.opacity) << num(spot.feather);
        for (const QPointF& point : spot.path)
            fields << num(point.x()) + QLatin1Char(':') + num(point.y());
        record += QLatin1Char('~') + fields.join(QLatin1Char(','));

        parts.append(record);
    }
    for (const AcrRawRedEye& eye : redEyes) {
        QStringList fields;
        fields << num(eye.x) << num(eye.y) << num(eye.width) << num(eye.height)
               << QString::number(eye.pupil, 'f', 3) << QString::number(eye.darken, 'f', 3);
        QString record = QStringLiteral("redeye:") + fields.join(QLatin1Char(','));
        fields.clear();
        fields << num(eye.pet) << num(eye.catchlight) << num(eye.lightX) << num(eye.lightY);

        record += QLatin1Char('~') + fields.join(QLatin1Char(','));

        parts.append(record);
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
        QString record = QStringLiteral("local:") + fields.join(QLatin1Char(','));
        fields.clear();
        fields << num(local.flow) << num(local.density) << num(local.autoMask) << num(local.angle)
               << num(local.invert) << num(local.range) << num(local.low) << num(local.high)
               << num(local.color) << num(local.tolerance) << num(local.whites) << num(local.blacks)
               << num(local.texture) << num(local.dehaze) << num(local.sharpness)
               << num(local.noise) << num(local.moire) << num(local.defringe) << num(local.wash)
               << num(local.amount);

        record += QLatin1Char('~') + fields.join(QLatin1Char(','));
        for (const auto& stroke : local.strokes) {
            QStringList fields;
            fields << num(stroke.erase) << num(stroke.radius) << num(stroke.feather)
                   << num(stroke.flow) << num(stroke.density) << num(stroke.autoMask);
            for (const QPointF& point : stroke.points)
                fields << num(point.x()) + QLatin1Char(':') + num(point.y());
            record += QLatin1Char('~') + fields.join(QLatin1Char(','));
        }
        parts.append(record);
    }
    // Overlapping corrections must replay in creation order.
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
        const auto records = record.mid(colon + 1).split(QLatin1Char('~'));
        const QString value = records.first();
        const auto parameters = records.value(1).split(QLatin1Char(','));
        if (key == QStringLiteral("flip")) {
            if (value == QStringLiteral("x"))
                state.flipX = true;
            if (value == QStringLiteral("y"))
                state.flipY = true;
        }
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
                    spot.mode = n[3] == 1.0 ? 1 : 0;
                    if (parameters.size() >= 4) {
                        spot.sourceX = std::clamp(parameter(parameters[0]), -1.0, 1.0);
                        spot.sourceY = std::clamp(parameter(parameters[1]), -1.0, 1.0);
                        spot.opacity = std::clamp(parameter(parameters[2]), 0.0, 100.0);
                        spot.feather = std::clamp(parameter(parameters[3]), 0.0, 1.0);
                    }
                    spot.path = pathPoints(parameters);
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
                    if (parameters.size() >= 4) {
                        eye.pet = parameter(parameters[0]) != 0.0;
                        eye.catchlight = parameter(parameters[1]) != 0.0;
                        eye.lightX = std::clamp(parameter(parameters[2]), 0.0, 1.0);
                        eye.lightY = std::clamp(parameter(parameters[3]), 0.0, 1.0);
                    }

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
                        if (xy.size() == 2 && parseDouble(xy[0], &x) && parseDouble(xy[1], &y)) {
                            local.points.append(
                                QPointF(std::clamp(x, 0.0, 1.0), std::clamp(y, 0.0, 1.0)));
                        }
                    }
                    if (!local.points.isEmpty()) {
                        if (parameters.size() >= 20) {
                            local.flow = std::clamp(parameter(parameters[0]), 0.0, 100.0);
                            local.density = std::clamp(parameter(parameters[1]), 0.0, 100.0);
                            local.autoMask = parameter(parameters[2]) != 0.0;
                            local.angle = std::clamp(parameter(parameters[3]), -180.0, 180.0);
                            local.invert = parameter(parameters[4]) != 0.0;
                            local.range = std::clamp(parameter(parameters[5]), 0.0, 3.0);
                            local.low = std::clamp(parameter(parameters[6]), 0.0, 100.0);
                            local.high = std::clamp(parameter(parameters[7]), 0.0, 100.0);
                            local.color = std::clamp(parameter(parameters[8]), 0.0, 16777215.0);
                            local.tolerance = std::clamp(parameter(parameters[9]), 0.0, 100.0);
                            local.whites = std::clamp(parameter(parameters[10]), -100.0, 100.0);
                            local.blacks = std::clamp(parameter(parameters[11]), -100.0, 100.0);
                            local.texture = std::clamp(parameter(parameters[12]), -100.0, 100.0);
                            local.dehaze = std::clamp(parameter(parameters[13]), -100.0, 100.0);
                            local.sharpness = std::clamp(parameter(parameters[14]), -100.0, 100.0);
                            local.noise = std::clamp(parameter(parameters[15]), -100.0, 100.0);
                            local.moire = std::clamp(parameter(parameters[16]), -100.0, 100.0);
                            local.defringe = std::clamp(parameter(parameters[17]), -100.0, 100.0);
                            local.wash = std::clamp(parameter(parameters[18]), 0.0, 16777215.0);
                            local.amount = std::clamp(parameter(parameters[19]), 0.0, 100.0);
                        }
                        for (int index = 2; index < records.size(); ++index) {
                            const auto parameters = records[index].split(QLatin1Char(','));
                            if (parameters.size() < 7)
                                continue;
                            AcrRawStroke stroke;
                            stroke.erase = parameter(parameters[0]) != 0.0;
                            stroke.radius = std::clamp(parameter(parameters[1]), 0.001, 0.5);
                            stroke.feather = std::clamp(parameter(parameters[2]), 0.0, 1.0);
                            stroke.flow = std::clamp(parameter(parameters[3]), 0.0, 100.0);
                            stroke.density = std::clamp(parameter(parameters[4]), 0.0, 100.0);
                            stroke.autoMask = parameter(parameters[5]) != 0.0;
                            stroke.points = pathPoints(parameters);
                            if (!stroke.points.isEmpty())
                                local.strokes.append(stroke);
                        }
                        state.locals.append(local);
                    }
                }
            }
        }
    }
    return state;
}

} // namespace pictura
