#pragma once

#include <QtCore/QByteArray>
#include <QtCore/QList>
#include <QtCore/QJsonObject>
#include <QtCore/QJsonArray>
#include <QtCore/QMap>
#include <QtCore/QObject>
#include <QtCore/QSet>
#include <QtCore/QStringList>
#include <QtGui/QColor>
#include <QtGui/QImage>

#include <array>
#include <memory>

namespace pictura {

enum class PresetType { Brushes, Swatches, Gradients, Styles, Patterns, Contours, CustomShapes, Tools };
inline constexpr int presetTypeCount = 8;

struct PresetRow {
    quint64 id = 0;
    QString name;
    QColor color;
    QByteArray native;
    QJsonObject values;
    QImage preview{};
};
using PresetRows = QList<PresetRow>;

struct SwatchGroup {
    QString id;
    QString parent;
    QString name;
    bool expanded = false;
};

using SwatchGroups = QList<SwatchGroup>;
// The group a brush is listed under; absent for a brush in its default section.
inline const QString brushGroupKey = QStringLiteral("group");
inline const QString swatchGroupKey = QStringLiteral("swatchGroup");

struct PresetImport {
    bool ok = false;
    bool explicitEmpty = false;
    PresetRows rows;
    QString diagnostics;
    SwatchGroups swatchGroups{};
};

PresetRow makeSwatchPreset(const QString& name, const QColor& color);
PresetRow makeBuiltinPreset(PresetType type, const QString& name, int index);
QString presetTypeName(PresetType type);
QString presetFileFilter(PresetType type, bool save);
QString presetLibraryFolder(PresetType type);
QStringList discoveredPresetFiles(PresetType type);
PresetImport readPresetLibrary(PresetType type, const QString& extension, const QByteArray& bytes,
                               const QString& brushGroup = {});
PresetImport readPresetFile(const QString& path, PresetType type);
// List `row` under `group`, or under its default section when it is empty.
bool setBrushGroup(PresetRow& row, const QString& group);
bool savePresetFile(const QString& path, PresetType type, const PresetRows& rows, QString* error = nullptr);

struct SwatchExport {
    PresetRows rows;
    SwatchGroups groups;
    QJsonArray layout;
};

PresetImport defaultSwatchPalette();
PresetImport mergeSwatchImport(PresetImport report, PresetRows rows, SwatchGroups groups);
SwatchExport makeSwatchExport(const PresetRows& library, const SwatchGroups& groups, const QSet<quint64>& colors,
                             const QSet<QString>& selectedGroups, bool entireLibrary = false);
bool saveSwatchLibrary(const QString& path, const SwatchExport& selection, QString* error = nullptr);

struct StagedPresetImport;
std::shared_ptr<StagedPresetImport> stagePresetImport(PresetType type, const PresetRows& rows, QString* error,
                                                      SwatchGroups groups = {});

using PresetSnapshot = QMap<PresetType, QByteArray>;
bool collectPresetSnapshot(PresetSnapshot* snapshot, QString* error);
bool validatePresetSnapshot(const PresetSnapshot& snapshot, QString* error);
bool publishPresetSnapshot(const PresetSnapshot& snapshot, QString* error);
QString presetTypeKey(PresetType type);

class PresetStore : public QObject {
    Q_OBJECT

public:
    explicit PresetStore(QObject* parent = nullptr);
    static PresetStore& current();

    const PresetRows& rows(PresetType type) const;
    const SwatchGroups& swatchGroups() const { return swatchGroups_; }
    bool replaceSwatches(PresetRows rows, SwatchGroups groups, QString* error = nullptr);
    bool appendLegacySwatches(QString* error = nullptr);
    bool replace(PresetType type, PresetRows rows, QString* error = nullptr);
    bool append(PresetType type, const PresetRows& rows, QString* error = nullptr);
    bool reset(PresetType type, bool appendDefaults, QString* error = nullptr);
    bool resetAll(QString* error = nullptr);
    bool commitImport(PresetType type, const PresetImport& report, bool replaceList,
                      bool acceptPartial, QString* error = nullptr);
    bool commitStagedImport(PresetType type, PresetRows rows, const std::shared_ptr<StagedPresetImport>& staged, QString* error);
    quint64 beginImport(PresetType type);
    bool isCurrentImport(PresetType type, quint64 request) const;
    void cancelImport(PresetType type, quint64 request);

signals:
    void changed(int type);

private:
    void assignIds(PresetRows& rows);

    SwatchGroups swatchGroups_;
    std::array<PresetRows, presetTypeCount> lists_;
    std::array<quint64, presetTypeCount> imports_{};
    quint64 nextId_ = 1;
};

} // namespace pictura
