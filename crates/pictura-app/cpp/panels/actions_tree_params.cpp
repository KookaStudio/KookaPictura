#include "actions_tree_params.h"

#include <QtCore/QCoreApplication>
#include <QtCore/QJsonArray>
#include <QtCore/QJsonDocument>

#include <algorithm>
#include <cmath>

#include "blend_modes.h"

namespace pictura {

namespace {

void sortByOrder(QStringList& keys, const QStringList& order)
{
    const auto rank = [&order](const QString& key) {
        const int index = order.indexOf(key);
        return index < 0 ? order.size() : index;
    };
    std::stable_sort(keys.begin(), keys.end(), [&rank](const QString& a, const QString& b) {
        return rank(a) < rank(b);
    });
}

} // namespace

QString actionValueText(const QJsonValue& value)
{
    if (value.isString()) {
        return value.toString();
    }
    if (value.isBool()) {
        return value.toBool() ? QStringLiteral("true") : QStringLiteral("false");
    }
    if (value.isDouble()) {
        const double number = value.toDouble();
        if (std::isfinite(number) && number == std::trunc(number)
            && std::fabs(number) <= 9007199254740992.0) {
            return QString::number(static_cast<qint64>(number));
        }
        return QString::number(number, 'g', 15);
    }
    if (value.isNull()) {
        return QStringLiteral("null");
    }
    return QString::fromUtf8(QJsonDocument(QJsonArray{value}).toJson(QJsonDocument::Compact));
}

QString actionShortJson(const QJsonObject& params)
{
    QStringList parts;
    for (auto it = params.constBegin(); it != params.constEnd(); ++it) {
        parts << it.key() + QStringLiteral(": ") + actionValueText(it.value());
    }
    return parts.join(QStringLiteral(", "));
}

QStringList orderedActionParamKeys(const QString& commandId, const QJsonObject& params)
{
    QStringList keys = params.keys();
    if (commandId.startsWith(QLatin1String("type."))) {
        keys.removeAll(QStringLiteral("spec"));
    }
    if (commandId == QLatin1String("edit.fill")) {
        keys.removeAll(QStringLiteral("wholeLayer"));
        if (!params.value(QStringLiteral("preserveTransparency")).toBool()) {
            keys.removeAll(QStringLiteral("preserveTransparency"));
        }
        sortByOrder(keys, {QStringLiteral("contents"), QStringLiteral("opacity"),
                           QStringLiteral("mode"), QStringLiteral("preserveTransparency")});
    } else if (commandId.startsWith(QLatin1String("image.mode."))) {
        if (!params.value(QStringLiteral("rasterizeTypeLayer")).toBool()) {
            keys.removeAll(QStringLiteral("rasterizeTypeLayer"));
        }
        sortByOrder(keys, {QStringLiteral("mode"), QStringLiteral("rasterizeTypeLayer")});
    } else if (commandId == QLatin1String("image.canvas.size")) {
        keys.removeAll(QStringLiteral("color"));
        sortByOrder(keys, {QStringLiteral("widthPercent"), QStringLiteral("heightPercent"),
                           QStringLiteral("horizontal"), QStringLiteral("vertical"),
                           QStringLiteral("width"), QStringLiteral("height"),
                           QStringLiteral("anchor")});
    } else if (commandId == QLatin1String("select.set")
               || commandId == QLatin1String("select.addChannel")
               || commandId == QLatin1String("select.subtractChannel")
               || commandId == QLatin1String("panel.channels.select")) {
        keys.removeAll(QStringLiteral("channel"));
        if (commandId == QLatin1String("select.set")) {
            sortByOrder(keys, {QStringLiteral("to"), QStringLiteral("top"),
                               QStringLiteral("left"), QStringLiteral("bottom"),
                               QStringLiteral("right")});
        }
    } else if (commandId == QLatin1String("panel.channels.new")) {
        sortByOrder(keys, {QStringLiteral("new"), QStringLiteral("name"),
                           QStringLiteral("colorIndicates"), QStringLiteral("color"),
                           QStringLiteral("red"), QStringLiteral("green"),
                           QStringLiteral("blue"), QStringLiteral("opacity")});
    } else if (commandId == QLatin1String("edit.transform.translate")) {
        keys.removeAll(QStringLiteral("y"));
        if (!params.value(QStringLiteral("relative")).toBool(true)) {
            keys.removeAll(QStringLiteral("relative"));
        }
        sortByOrder(keys, {QStringLiteral("x"), QStringLiteral("relative")});
    } else if (commandId == QLatin1String("edit.transform.current")) {
        keys.removeAll(QStringLiteral("translateInchesY"));
        keys.removeAll(QStringLiteral("distortY"));
        sortByOrder(keys, {QStringLiteral("center"), QStringLiteral("translateInchesX"),
                           QStringLiteral("heightPercent"), QStringLiteral("distortX")});
    } else if (commandId == QLatin1String("layer.new.layer")) {
        sortByOrder(keys, {QStringLiteral("using"), QStringLiteral("name")});
    } else if (commandId == QLatin1String("layer.merge.visible")) {
        if (!params.value(QStringLiteral("duplicate")).toBool()) {
            keys.removeAll(QStringLiteral("duplicate"));
        }
    } else if (commandId == QLatin1String("layer.new.adjustment")) {
        if (!params.value(QStringLiteral("clipping")).toBool()) {
            keys.removeAll(QStringLiteral("clipping"));
        }
        sortByOrder(keys, {QStringLiteral("using"), QStringLiteral("new"),
                           QStringLiteral("opacity"), QStringLiteral("clipping"),
                           QStringLiteral("kind"), QStringLiteral("with"),
                           QStringLiteral("gradientName"), QStringLiteral("form"),
                           QStringLiteral("interpolation"), QStringLiteral("colors"),
                           QStringLiteral("stops"), QStringLiteral("transparency"),
                           QStringLiteral("opacityStops"), QStringLiteral("colorize"),
                           QStringLiteral("adjustmentList"), QStringLiteral("adjustmentItem"),
                           QStringLiteral("hue"), QStringLiteral("saturation"),
                           QStringLiteral("lightness"), QStringLiteral("name"),
                           QStringLiteral("color"), QStringLiteral("blend")});
    } else if (commandId == QLatin1String("panel.color.foreground")) {
        sortByOrder(keys, {QStringLiteral("space"), QStringLiteral("cyan"),
                           QStringLiteral("magenta"), QStringLiteral("yellow"),
                           QStringLiteral("black")});
    } else if (commandId == QLatin1String("filter.noise.add.noise")) {
        keys.removeAll(QStringLiteral("kind"));
        keys.removeAll(QStringLiteral("params"));
        sortByOrder(keys, {QStringLiteral("amount"), QStringLiteral("distribution"),
                           QStringLiteral("monochromatic")});
    } else if (commandId == QLatin1String("filter.blur.motion.blur")) {
        keys.removeAll(QStringLiteral("kind"));
        keys.removeAll(QStringLiteral("params"));
        sortByOrder(keys, {QStringLiteral("angle"), QStringLiteral("distance")});
    } else if (commandId == QLatin1String("filter.blur.gaussian.blur")) {
        keys.removeAll(QStringLiteral("kind"));
        keys.removeAll(QStringLiteral("params"));
        sortByOrder(keys, {QStringLiteral("radius")});
    } else if (commandId == QLatin1String("filter.distort.ripple")) {
        keys.removeAll(QStringLiteral("kind"));
        keys.removeAll(QStringLiteral("params"));
        sortByOrder(keys, {QStringLiteral("amount"), QStringLiteral("size")});
    } else if (commandId == QLatin1String("filter.render.clouds")
               || commandId == QLatin1String("filter.stylize.find.edges")) {
        keys.removeAll(QStringLiteral("kind"));
        keys.removeAll(QStringLiteral("params"));
    } else if (commandId == QLatin1String("filter.sketch.plaster")) {
        keys.removeAll(QStringLiteral("kind"));
        keys.removeAll(QStringLiteral("params"));
        sortByOrder(keys, {QStringLiteral("imageBalance"), QStringLiteral("smoothness"),
                           QStringLiteral("lightDirection")});
    } else if (commandId == QLatin1String("filter.sharpen.unsharp.mask")) {
        keys.removeAll(QStringLiteral("kind"));
        keys.removeAll(QStringLiteral("params"));
        sortByOrder(keys, {QStringLiteral("radius"), QStringLiteral("amount"),
                           QStringLiteral("threshold")});
    } else if (commandId == QLatin1String("image.adjustments.levels")) {
        keys.removeAll(QStringLiteral("inputWhite"));
        sortByOrder(keys, {QStringLiteral("adjustmentList"), QStringLiteral("adjustmentItem"),
                           QStringLiteral("channel"), QStringLiteral("inputBlack"),
                           QStringLiteral("gamma")});
    } else if (commandId == QLatin1String("image.adjustments.curves")) {
        sortByOrder(keys, {QStringLiteral("adjustmentList"), QStringLiteral("adjustmentItem"),
                           QStringLiteral("channel"), QStringLiteral("curve"),
                           QStringLiteral("points")});
    } else if (commandId == QLatin1String("image.adjustments.color.balance")) {
        sortByOrder(keys, {QStringLiteral("shadowLevels"), QStringLiteral("midtoneLevels"),
                           QStringLiteral("highlightLevels"),
                           QStringLiteral("preserveLuminosity")});
    } else if (commandId == QLatin1String("image.adjustments.huesaturation")) {
        sortByOrder(keys, {QStringLiteral("colorize"), QStringLiteral("adjustmentList"),
                           QStringLiteral("adjustmentItem"), QStringLiteral("hue"),
                           QStringLiteral("saturation"), QStringLiteral("lightness")});
    } else if (commandId == QLatin1String("image.adjustments.channel.mixer")) {
        sortByOrder(keys, {QStringLiteral("monochrome"), QStringLiteral("output"),
                           QStringLiteral("red"), QStringLiteral("green"),
                           QStringLiteral("blue"), QStringLiteral("constant")});
    } else if (commandId == QLatin1String("layer.style.set")) {
        sortByOrder(keys, {QStringLiteral("to"), QStringLiteral("globalAngle"),
                           QStringLiteral("bevel"), QStringLiteral("bevelHighlightOpacity"),
                           QStringLiteral("bevelShadowOpacity"), QStringLiteral("bevelStyle"),
                           QStringLiteral("bevelDepth"), QStringLiteral("bevelSize"),
                           QStringLiteral("innerShadow"),
                           QStringLiteral("innerShadowDistance"),
                           QStringLiteral("innerShadowSize")});
    } else if (commandId == QLatin1String("panel.channels.delete")) {
        keys.removeAll(QStringLiteral("channel"));
    } else if (commandId == QLatin1String("layer.duplicate.layer")) {
        sortByOrder(keys, {QStringLiteral("name")});
    } else if (commandId == QLatin1String("layer.blend.mode")) {
        sortByOrder(keys, {QStringLiteral("to"), QStringLiteral("blend")});
    } else if (commandId == QLatin1String("layer.opacity")) {
        sortByOrder(keys, {QStringLiteral("to"), QStringLiteral("opacity")});
    } else if (commandId == QLatin1String("file.save")
               || commandId == QLatin1String("file.saveAs")) {
        if (params.value(QStringLiteral("in")).toString().isEmpty()) {
            keys.removeAll(QStringLiteral("in"));
        }
        if (!params.value(QStringLiteral("lowerCase")).toBool()) {
            keys.removeAll(QStringLiteral("lowerCase"));
        }
        sortByOrder(keys, {QStringLiteral("as"), QStringLiteral("preset"),
                           QStringLiteral("description"), QStringLiteral("downsamplePpi"),
                           QStringLiteral("downsampleAbovePpi"), QStringLiteral("compression"),
                           QStringLiteral("registryName"), QStringLiteral("in"),
                           QStringLiteral("lowerCase")});
    }
    return keys;
}

QString actionParamDisplayName(const QString& commandId, const QString& key,
                               const QJsonValue& value, const QJsonObject& params)
{
    const auto translate = [](const char* text) {
        return QCoreApplication::translate("ActionsTreeModel", text);
    };
    const auto channelText = [&](const QJsonValue& value) {
        const QString channel = value.toString();
        const QString label = channel == QLatin1String("composite")
                                  ? translate("composite channel")
                              : channel == QLatin1String("red") ? translate("red channel")
                              : channel == QLatin1String("green") ? translate("green channel")
                              : channel == QLatin1String("blue") ? translate("blue channel")
                                                                 : actionValueText(value);
        return translate("Channel: %1").arg(label);
    };
    if (commandId == QLatin1String("panel.history.newSnapshot")) {
        if (key == QLatin1String("from")
            && value.toString() == QLatin1String("currentHistoryState")) {
            return translate("From: Current History State");
        }
        if (key == QLatin1String("using") && value.toString() == QLatin1String("fullDocument")) {
            return translate("Using: full document");
        }
    } else if (commandId.startsWith(QLatin1String("image.mode."))
               && key == QLatin1String("mode")) {
        const QString mode = value.toString();
        const QString label = mode == QLatin1String("rgb")       ? translate("RGB color mode")
                              : mode == QLatin1String("grayscale") ? translate("grayscale mode")
                              : mode == QLatin1String("cmyk")    ? translate("CMYK color mode")
                              : mode == QLatin1String("lab")     ? translate("Lab color mode")
                              : mode == QLatin1String("indexed") ? translate("Indexed Color")
                              : actionValueText(value);
        return translate("To: %1").arg(label);
    } else if (commandId.startsWith(QLatin1String("image.mode."))
               && key == QLatin1String("rasterizeTypeLayer") && value.toBool()) {
        return translate("Rasterize Type Layer");
    } else if (commandId == QLatin1String("image.canvas.size")) {
        if (key == QLatin1String("widthPercent")) {
            return translate("Width: %1%").arg(actionValueText(value));
        }
        if (key == QLatin1String("heightPercent")) {
            return translate("Height: %1%").arg(actionValueText(value));
        }
        if (key == QLatin1String("horizontal")) {
            return translate("Horizontal: %1").arg(actionValueText(value));
        }
        if (key == QLatin1String("vertical")) {
            return translate("Vertical: %1").arg(actionValueText(value));
        }
        if (key == QLatin1String("width")) {
            return translate("Width: %1 pixels").arg(actionValueText(value));
        }
        if (key == QLatin1String("height")) {
            return translate("Height: %1 pixels").arg(actionValueText(value));
        }
    } else if (commandId == QLatin1String("select.modify.feather")
               && key == QLatin1String("radius")) {
        return translate("Radius: %1 pixels").arg(actionValueText(value));
    } else if (commandId == QLatin1String("layer.show.layers")
               && key == QLatin1String("toggleOthers") && value.toBool()) {
        return translate("With Toggle Others");
    } else if (commandId == QLatin1String("select.set")) {
        if (key == QLatin1String("to") && value.toString() == QLatin1String("all")) {
            return translate("To: all");
        }
        if (key == QLatin1String("to") && value.toString() == QLatin1String("channel")) {
            return translate("To: channel “%1”")
                .arg(params.value(QStringLiteral("channel")).toString());
        }
        if (key == QLatin1String("to") && value.toString() == QLatin1String("none")) {
            return translate("To: none");
        }
        if (key == QLatin1String("to") && value.toString() == QLatin1String("rectangle")) {
            return translate("To: rectangle");
        }
        if (key == QLatin1String("top")) {
            return translate("Top: %1%").arg(actionValueText(value));
        }
        if (key == QLatin1String("left")) {
            return translate("Left: %1%").arg(actionValueText(value));
        }
        if (key == QLatin1String("bottom")) {
            return translate("Bottom: %1%").arg(actionValueText(value));
        }
        if (key == QLatin1String("right")) {
            return translate("Right: %1%").arg(actionValueText(value));
        }
    } else if (commandId == QLatin1String("select.addChannel")
               && key == QLatin1String("to") && value.toString() == QLatin1String("selection")) {
        return translate("To: Selection");
    } else if (commandId == QLatin1String("select.subtractChannel")
               && key == QLatin1String("from")
               && value.toString() == QLatin1String("selection")) {
        return translate("From: Selection");
    } else if ((commandId == QLatin1String("select.duplicateSelection")
                || commandId == QLatin1String("panel.channels.duplicate")
                || commandId == QLatin1String("layer.duplicate.layer"))
               && key == QLatin1String("name")) {
        return translate("Name: “%1”").arg(actionValueText(value));
    } else if (commandId == QLatin1String("panel.channels.new")) {
        if (key == QLatin1String("new")) {
            return translate("New: %1").arg(actionValueText(value));
        }
        if (key == QLatin1String("name")) {
            return translate("Name: “%1”").arg(actionValueText(value));
        }
        if (key == QLatin1String("colorIndicates")) {
            if (value.toString() == QLatin1String("maskedAreas")) {
                return translate("Color Indicates: masked areas");
            }
            if (value.toString() == QLatin1String("selectedAreas")) {
                return translate("Color Indicates: selected areas");
            }
        }
        if (key == QLatin1String("color") && value.toString() == QLatin1String("rgb")) {
            return translate("Color: RGB color");
        }
        if (key == QLatin1String("red")) {
            return translate("Red: %1").arg(value.toInt());
        }
        if (key == QLatin1String("green")) {
            return translate("Green: %1").arg(value.toInt());
        }
        if (key == QLatin1String("blue")) {
            return translate("Blue: %1").arg(value.toInt());
        }
        if (key == QLatin1String("opacity")) {
            return translate("Opacity: %1").arg(value.toInt());
        }
    } else if (commandId == QLatin1String("edit.transform.translate")) {
        if (key == QLatin1String("x")) {
            return translate("Position: %1 pixels, %2 pixels")
                .arg(actionValueText(params.value(QStringLiteral("x"))),
                     actionValueText(params.value(QStringLiteral("y"))));
        }
        if (key == QLatin1String("relative") && value.toBool()) {
            return translate("With Relative");
        }
    } else if (commandId == QLatin1String("edit.transform.current")) {
        if (key == QLatin1String("center")) {
            return translate("Center: %1").arg(actionValueText(value));
        }
        if (key == QLatin1String("translateInchesX")) {
            return translate("Translate: %1 Inches, %2 Inches")
                .arg(actionValueText(params.value(QStringLiteral("translateInchesX"))),
                     actionValueText(params.value(QStringLiteral("translateInchesY"))));
        }
        if (key == QLatin1String("heightPercent")) {
            return translate("Height: %1%").arg(actionValueText(value));
        }
        if (key == QLatin1String("distortX")) {
            return translate("Distort: %1%, %2%")
                .arg(actionValueText(params.value(QStringLiteral("distortX"))),
                     actionValueText(params.value(QStringLiteral("distortY"))));
        }
    } else if (commandId == QLatin1String("edit.fill")) {
        if (key == QLatin1String("contents")) {
            const QString contents = value.toString();
            const QString label = contents == QLatin1String("foreground") ? translate("foreground color")
                                  : contents == QLatin1String("background") ? translate("background color")
                                  : actionValueText(value);
            return translate("Using: %1").arg(label);
        }
        if (key == QLatin1String("opacity")) {
            return translate("Opacity: %1%").arg(value.toInt());
        }
        if (key == QLatin1String("mode")) {
            return translate("Mode: %1").arg(actionValueText(value));
        }
        if (key == QLatin1String("preserveTransparency") && value.toBool()) {
            return translate("With Preserve Transparency");
        }
    } else if (commandId == QLatin1String("layer.new.layer")) {
        if (key == QLatin1String("using")) {
            return translate("Using: %1").arg(actionValueText(value));
        }
        if (key == QLatin1String("name")) {
            return translate("Name: “%1”").arg(actionValueText(value));
        }
    } else if (commandId == QLatin1String("layer.merge.visible")) {
        if (key == QLatin1String("duplicate") && value.toBool()) {
            return translate("With Duplicate");
        }
    } else if (commandId == QLatin1String("layer.new.adjustment")) {
        if (key == QLatin1String("using")) {
            return translate("Using: %1").arg(actionValueText(value));
        }
        if (key == QLatin1String("new")) {
            const QString kind = actionValueText(value);
            if (kind == QLatin1String("adjustment layer")
                || kind == QLatin1String("adjustmentLayer")) {
                return translate("New: adjustment layer");
            }
            return translate("New: %1").arg(kind);
        }
        if (key == QLatin1String("opacity")) {
            const int percent = qRound(value.toDouble() * 100.0 / 255.0);
            return translate("Opacity: %1%").arg(percent);
        }
        if (key == QLatin1String("clipping") && value.toBool()) {
            return translate("With Clipping Mask");
        }
        if (key == QLatin1String("kind")) {
            if (value.toString() == QLatin1String("hue-saturation")) {
                return translate("Type: hue/saturation");
            }
            if (value.toString() == QLatin1String("gradient-map")) {
                return translate("Type: gradient map");
            }
            return translate("Type: %1").arg(actionValueText(value));
        }
        if (key == QLatin1String("with")) {
            return translate("With: %1").arg(actionValueText(value));
        }
        if (key == QLatin1String("gradientName")) {
            return translate("Name: “%1”").arg(actionValueText(value));
        }
        if (key == QLatin1String("form")) {
            return translate("Form: %1").arg(actionValueText(value));
        }
        if (key == QLatin1String("interpolation")) {
            return translate("Interpolation: %1").arg(actionValueText(value));
        }
        if (key == QLatin1String("colors")) {
            return translate("Colors: %1").arg(actionValueText(value));
        }
        if (key == QLatin1String("transparency")) {
            return translate("Transparency: %1").arg(actionValueText(value));
        }
        if (key == QLatin1String("colorize")) {
            return value.toBool() ? translate("With Colorize")
                                  : translate("Without Colorize");
        }
        if (key == QLatin1String("adjustmentList")) {
            return translate("Adjustment: %1").arg(actionValueText(value));
        }
        if (key == QLatin1String("adjustmentItem")) {
            return actionValueText(value);
        }
        if (key == QLatin1String("hue")) {
            return translate("Hue: %1").arg(actionValueText(value));
        }
        if (key == QLatin1String("saturation")) {
            return translate("Saturation: %1").arg(actionValueText(value));
        }
        if (key == QLatin1String("lightness")) {
            return translate("Lightness: %1").arg(actionValueText(value));
        }
        if (key == QLatin1String("name")) {
            return translate("Name: “%1”").arg(actionValueText(value));
        }
    } else if (commandId == QLatin1String("panel.color.foreground")) {
        if (key == QLatin1String("space")) {
            if (value.toString() == QLatin1String("cmyk")) {
                return translate("To: CMYK color");
            }
            if (value.toString() == QLatin1String("rgb")) {
                return translate("To: RGB color");
            }
        }
        if (key == QLatin1String("cyan")) {
            return translate("Cyan: %1").arg(actionValueText(value));
        }
        if (key == QLatin1String("magenta")) {
            return translate("Magenta: %1").arg(actionValueText(value));
        }
        if (key == QLatin1String("yellow")) {
            return translate("Yellow: %1").arg(actionValueText(value));
        }
        if (key == QLatin1String("black")) {
            return translate("Black: %1").arg(actionValueText(value));
        }
    } else if (commandId == QLatin1String("filter.noise.add.noise")) {
        if (key == QLatin1String("amount")) {
            return translate("Amount: %1").arg(actionValueText(value));
        }
        if (key == QLatin1String("distribution")) {
            return translate("Distribution: %1").arg(actionValueText(value));
        }
        if (key == QLatin1String("monochromatic")) {
            return value.toBool() ? translate("With Monochromatic")
                                  : translate("Monochromatic");
        }
    } else if (commandId == QLatin1String("filter.blur.motion.blur")) {
        if (key == QLatin1String("angle")) {
            return translate("Angle: %1").arg(actionValueText(value));
        }
        if (key == QLatin1String("distance")) {
            return translate("Distance: %1").arg(actionValueText(value));
        }
    } else if (commandId == QLatin1String("filter.blur.gaussian.blur")) {
        if (key == QLatin1String("radius")) {
            return translate("Radius: %1").arg(actionValueText(value));
        }
    } else if (commandId == QLatin1String("filter.distort.ripple")) {
        if (key == QLatin1String("amount")) {
            return translate("Amount: %1").arg(actionValueText(value));
        }
        if (key == QLatin1String("size")) {
            return translate("Size: %1").arg(actionValueText(value));
        }
    } else if (commandId == QLatin1String("filter.sketch.plaster")) {
        if (key == QLatin1String("imageBalance")) {
            return translate("Image Balance: %1").arg(actionValueText(value));
        }
        if (key == QLatin1String("smoothness")) {
            return translate("Smoothness: %1").arg(actionValueText(value));
        }
        if (key == QLatin1String("lightDirection")) {
            return translate("Light Direction: %1").arg(actionValueText(value));
        }
    } else if (commandId == QLatin1String("filter.sharpen.unsharp.mask")) {
        if (key == QLatin1String("radius")) {
            return translate("Radius: %1").arg(actionValueText(value));
        }
        if (key == QLatin1String("amount")) {
            return translate("Amount: %1").arg(actionValueText(value));
        }
        if (key == QLatin1String("threshold")) {
            return translate("Threshold: %1").arg(actionValueText(value));
        }
    } else if (commandId == QLatin1String("image.adjustments.levels")) {
        if (key == QLatin1String("adjustmentList")) {
            return translate("Adjustment: %1").arg(actionValueText(value));
        }
        if (key == QLatin1String("adjustmentItem")) {
            return actionValueText(value);
        }
        if (key == QLatin1String("channel")) {
            return channelText(value);
        }
        if (key == QLatin1String("inputBlack")) {
            return translate("Input: %1, %2")
                .arg(actionValueText(value),
                     actionValueText(params.value(QStringLiteral("inputWhite"))));
        }
        if (key == QLatin1String("gamma")) {
            return translate("Gamma: %1").arg(actionValueText(value));
        }
    } else if (commandId == QLatin1String("image.adjustments.color.balance")) {
        const auto levelsText = [&](const QJsonValue& value) {
            QStringList parts;
            for (const QJsonValue& level : value.toArray()) {
                parts << actionValueText(level);
            }
            return parts.join(QStringLiteral(", "));
        };
        if (key == QLatin1String("shadowLevels")) {
            return translate("Shadow Levels: %1").arg(levelsText(value));
        }
        if (key == QLatin1String("midtoneLevels")) {
            return translate("Midtone Levels: %1").arg(levelsText(value));
        }
        if (key == QLatin1String("highlightLevels")) {
            return translate("Highlight Levels: %1").arg(levelsText(value));
        }
        if (key == QLatin1String("preserveLuminosity")) {
            return value.toBool() ? translate("With Preserve Luminosity")
                                  : translate("Without Preserve Luminosity");
        }
    } else if (commandId == QLatin1String("image.adjustments.curves")) {
        if (key == QLatin1String("adjustmentList")) {
            return translate("Adjustment: %1").arg(actionValueText(value));
        }
        if (key == QLatin1String("adjustmentItem")) {
            return actionValueText(value);
        }
        if (key == QLatin1String("channel")) {
            return channelText(value);
        }
        if (key == QLatin1String("curve")) {
            return translate("Curve: %1").arg(actionValueText(value));
        }
    } else if (commandId == QLatin1String("image.adjustments.channel.mixer")) {
        if (key == QLatin1String("monochrome")) {
            return value.toBool() ? translate("With Monochromatic")
                                  : translate("Monochromatic");
        }
        if (key == QLatin1String("output") && value.toString() == QLatin1String("black")) {
            return translate("Output Black: is a mixture of");
        }
        if (key == QLatin1String("red")) {
            return translate("Red: %1").arg(actionValueText(value));
        }
        if (key == QLatin1String("green")) {
            return translate("Green: %1").arg(actionValueText(value));
        }
        if (key == QLatin1String("blue")) {
            return translate("Blue: %1").arg(actionValueText(value));
        }
        if (key == QLatin1String("constant")) {
            return translate("Constant: %1").arg(actionValueText(value));
        }
    } else if (commandId == QLatin1String("image.adjustments.huesaturation")) {
        if (key == QLatin1String("colorize")) {
            return value.toBool() ? translate("With Colorize")
                                  : translate("Without Colorize");
        }
        if (key == QLatin1String("adjustmentList")) {
            return translate("Adjustment: %1").arg(actionValueText(value));
        }
        if (key == QLatin1String("adjustmentItem")) {
            return actionValueText(value);
        }
        if (key == QLatin1String("hue")) {
            return translate("Hue: %1").arg(actionValueText(value));
        }
        if (key == QLatin1String("saturation")) {
            return translate("Saturation: %1").arg(actionValueText(value));
        }
        if (key == QLatin1String("lightness")) {
            return translate("Lightness: %1").arg(actionValueText(value));
        }
    } else if (commandId == QLatin1String("layer.style.set")) {
        if (key == QLatin1String("to") && value.toString() == QLatin1String("layerStyles")) {
            return translate("To: layer styles");
        }
        if (key == QLatin1String("globalAngle")) {
            return translate("Global Angle: %1°").arg(actionValueText(value));
        }
        if (key == QLatin1String("bevel") && value.toBool()) {
            return translate("Bevel & Emboss: bevel & emboss");
        }
        if (key == QLatin1String("bevelHighlightOpacity")) {
            return translate("Highlight Opacity: %1%").arg(actionValueText(value));
        }
        if (key == QLatin1String("bevelShadowOpacity")) {
            return translate("Shadow Opacity: %1%").arg(actionValueText(value));
        }
        if (key == QLatin1String("bevelStyle")) {
            if (value.toString() == QLatin1String("innerBevel")) {
                return translate("Style: inner bevel");
            }
        }
        if (key == QLatin1String("bevelDepth")) {
            return translate("Depth: %1 pixels").arg(actionValueText(value));
        }
        if (key == QLatin1String("bevelSize")) {
            return translate("Size: %1 pixels").arg(actionValueText(value));
        }
        if (key == QLatin1String("innerShadow") && value.toBool()) {
            return translate("Inner Shadow: inner shadow");
        }
        if (key == QLatin1String("innerShadowDistance")) {
            return translate("Distance: %1 pixels").arg(actionValueText(value));
        }
        if (key == QLatin1String("innerShadowSize")) {
            return translate("Size: %1 pixels").arg(actionValueText(value));
        }
    } else if (commandId == QLatin1String("layer.arrange.backward")
               && key == QLatin1String("to")
               && value.toString() == QLatin1String("previousLayer")) {
        return translate("To: previous layer");
    } else if ((commandId == QLatin1String("layer.blend.mode")
                || commandId == QLatin1String("layer.opacity"))
               && key == QLatin1String("to")
               && value.toString() == QLatin1String("layer")) {
        return translate("To: layer");
    } else if (commandId == QLatin1String("layer.blend.mode")
               && key == QLatin1String("blend")) {
        return translate("Mode: %1").arg(blendModeName(actionValueText(value)).toLower());
    } else if (commandId == QLatin1String("layer.opacity")
               && key == QLatin1String("opacity")) {
        const int percent = qRound(value.toDouble() * 100.0 / 255.0);
        return translate("Opacity: %1%").arg(percent);
    } else if (commandId == QLatin1String("file.save")
               || commandId == QLatin1String("file.saveAs")) {
        if (key == QLatin1String("as")) {
            return translate("As: %1").arg(actionValueText(value));
        }
        if (key == QLatin1String("preset")) {
            return translate("Preset: “%1”").arg(actionValueText(value));
        }
        if (key == QLatin1String("description")) {
            return translate("Description: “%1”").arg(actionValueText(value));
        }
        if (key == QLatin1String("downsamplePpi")) {
            return translate("Downsample Size: %1 per inch").arg(actionValueText(value));
        }
        if (key == QLatin1String("downsampleAbovePpi")) {
            return translate("Downsample Threshold: %1 per inch").arg(actionValueText(value));
        }
        if (key == QLatin1String("compression")) {
            return translate("Compression Type: %1").arg(actionValueText(value));
        }
        if (key == QLatin1String("registryName")) {
            return translate("Registry Name: “%1”").arg(actionValueText(value));
        }
        if (key == QLatin1String("in")) {
            return translate("In: %1").arg(actionValueText(value));
        }
        if (key == QLatin1String("lowerCase") && value.toBool()) {
            return translate("With Lower Case");
        }
    }
    if (commandId == QLatin1String("tool.move") && key == QLatin1String("layerPaths")) {
        return key + QStringLiteral(": ")
            + value.toVariant().toStringList().join(QStringLiteral(", "));
    }
    return key + QStringLiteral(": ") + actionValueText(value);
}

} // namespace pictura
