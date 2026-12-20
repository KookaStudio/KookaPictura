#include "preset_store.h"

#include <QtCore/QHash>
#include <QtCore/QUuid>

namespace pictura {

PresetImport defaultSwatchPalette()
{
    PresetImport result;
    result.ok = true;
    const auto group = [&result](const QString& name) {
        const auto id = QUuid::createUuid().toString(QUuid::WithoutBraces);
        result.swatchGroups.push_back({id, {}, name});
        return id;
    };
    const auto add = [&result](const QString& id, const QString& name, const QColor& color) {
        auto row = makeSwatchPreset(name, color);
        row.values.insert(swatchGroupKey, id);
        result.rows.push_back(std::move(row));
    };
    const auto rgb = group(QObject::tr("RGB"));
    const QStringList hueNames{QObject::tr("Red"), QObject::tr("Yellow"), QObject::tr("Green"),
                               QObject::tr("Cyan"), QObject::tr("Blue"), QObject::tr("Magenta")};
    for (int i = 0; i < hueNames.size(); ++i) add(rgb, hueNames.at(i), QColor::fromHsv(i * 60, 255, 255));
    const auto cmyk = group(QObject::tr("CMYK"));
    const QStringList inkNames{hueNames.at(3), hueNames.at(5), hueNames.at(1), QObject::tr("Black")};
    const auto inks = readPresetLibrary(PresetType::Swatches, QStringLiteral("aco"),
        QByteArray::fromHex("00010004" "00020000ffffffffffff" "0002ffff0000ffffffff"
                            "0002ffffffff0000ffff" "0002ffffffffffff0000"));
    for (int i = 0; i < inkNames.size(); ++i) {
        auto row = inks.rows.value(i);
        if (row.native.isEmpty()) {
            add(cmyk, inkNames.at(i), QColor::fromCmyk(i == 0 ? 255 : 0, i == 1 ? 255 : 0,
                                                      i == 2 ? 255 : 0, i == 3 ? 255 : 0));
        } else {
            row.name = inkNames.at(i);
            row.values.insert(swatchGroupKey, cmyk);
            result.rows.push_back(std::move(row));
        }
    }
    const auto grayscale = group(QObject::tr("Grayscale"));
    for (int i = 0; i <= 5; ++i) {
        const int gray = i * 51;
        add(grayscale, QObject::tr("Gray %1%").arg(i * 20), QColor(gray, gray, gray));
    }
    const auto addHues = [&](const QString& name, int count, int offset, int saturation, int value) {
        const auto id = group(name);
        for (int i = 0; i < count; ++i) {
            add(id, QObject::tr("%1 %2").arg(name, hueNames.at(i)),
                QColor::fromHsv((i * 60 + offset) % 360, saturation, value));
        }
    };
    addHues(QObject::tr("Pastel"), 6, 14, 86, 242);
    addHues(QObject::tr("Light"), 6, 0, 126, 255);
    addHues(QObject::tr("Pure"), 6, 15, 235, 248);
    addHues(QObject::tr("Dark"), 6, 0, 220, 158);
    addHues(QObject::tr("Darker"), 4, 17, 211, 105);
    addHues(QObject::tr("Pale"), 4, 12, 45, 252);
    return result;
}

PresetImport mergeSwatchImport(PresetImport report, PresetRows rows, SwatchGroups groups)
{
    QSet<QString> existing;
    for (const auto& group : groups) existing.insert(group.id);
    QHash<QString, QString> renamed;
    for (auto& group : report.swatchGroups) {
        if (!existing.contains(group.id)) continue;
        const auto id = QUuid::createUuid().toString(QUuid::WithoutBraces);
        renamed.insert(group.id, id);
        group.id = id;
    }
    for (auto& group : report.swatchGroups) group.parent = renamed.value(group.parent, group.parent);
    for (auto& row : report.rows) {
        row.id = 0;
        const auto parent = row.values.value(swatchGroupKey).toString();
        if (renamed.contains(parent)) row.values.insert(swatchGroupKey, renamed.value(parent));
    }
    rows.append(report.rows);
    groups.append(report.swatchGroups);
    report.rows = std::move(rows);
    report.swatchGroups = std::move(groups);
    return report;
}

SwatchExport makeSwatchExport(const PresetRows& library, const SwatchGroups& groups, const QSet<quint64>& colors,
                             const QSet<QString>& selectedGroups, bool entireLibrary)
{
    QHash<QString, QList<qsizetype>> rowsByParent;
    QHash<QString, QList<qsizetype>> groupsByParent;
    for (qsizetype i = 0; i < library.size(); ++i) {
        const auto parent = library.at(i).values.value(swatchGroupKey).toString();
        rowsByParent[parent].push_back(i);
    }
    for (qsizetype i = 0; i < groups.size(); ++i) groupsByParent[groups.at(i).parent].push_back(i);

    SwatchExport result;
    const auto visit = [&](const auto& descend, const QString& parent, bool entireGroup) -> void {
        for (const auto i : rowsByParent.value(parent)) {
            const auto& row = library.at(i);
            if (!entireGroup && !colors.contains(row.id)) continue;
            result.layout.append(QJsonObject{{QStringLiteral("row"), int(result.rows.size())}});
            result.rows.push_back(row);
        }
        for (const auto i : groupsByParent.value(parent)) {
            const auto& group = groups.at(i);
            const auto start = result.layout.size();
            const auto groupIndex = result.groups.size();
            const bool whole = entireGroup || selectedGroups.contains(group.id);
            result.groups.push_back(group);
            result.layout.append(QJsonObject{{QStringLiteral("begin"), group.name}});
            descend(descend, group.id, whole);
            if (whole || result.layout.size() > start + 1) {
                result.layout.append(QJsonObject{{QStringLiteral("end"), true}});
            } else {
                result.layout.removeLast();
                result.groups.removeAt(groupIndex);
            }
        }
    };
    visit(visit, {}, entireLibrary);
    return result;
}

} // namespace pictura
