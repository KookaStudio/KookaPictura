#include "measurement_data_points.h"

#include <QtCore/QCoreApplication>
#include <QtCore/QDir>
#include <QtCore/QFile>
#include <QtCore/QFileInfo>
#include <QtCore/QJsonDocument>
#include <QtCore/QJsonObject>
#include <QtCore/QSaveFile>
#include <QtCore/QSignalBlocker>
#include <QtCore/QStandardPaths>
#include <QtWidgets/QCheckBox>
#include <QtWidgets/QComboBox>
#include <QtWidgets/QDialog>
#include <QtWidgets/QDialogButtonBox>
#include <QtWidgets/QGridLayout>
#include <QtWidgets/QGroupBox>
#include <QtWidgets/QInputDialog>
#include <QtWidgets/QLineEdit>
#include <QtWidgets/QPushButton>
#include <QtWidgets/QVBoxLayout>

#include <array>
#include <utility>

namespace pictura {
namespace {

constexpr auto kContext = "MeasurementDataPoints";

QString text(const char* label)
{
    return QCoreApplication::translate(kContext, label);
}

QString settingsPath()
{
    const QDir root(QStandardPaths::writableLocation(QStandardPaths::GenericConfigLocation));
    return root.filePath(QStringLiteral("kooka-pictura/measurement-data-points.json"));
}

constexpr std::array<const char*, kMeasurementColumns> kNames = {
    QT_TRANSLATE_NOOP("MeasurementDataPoints", "Label"),
    QT_TRANSLATE_NOOP("MeasurementDataPoints", "Document"),
    QT_TRANSLATE_NOOP("MeasurementDataPoints", "Source"),
    QT_TRANSLATE_NOOP("MeasurementDataPoints", "Date and Time"),
    QT_TRANSLATE_NOOP("MeasurementDataPoints", "Scale"),
    QT_TRANSLATE_NOOP("MeasurementDataPoints", "Scale Units"),
    QT_TRANSLATE_NOOP("MeasurementDataPoints", "Scale Factor"),
    QT_TRANSLATE_NOOP("MeasurementDataPoints", "Count"),
    QT_TRANSLATE_NOOP("MeasurementDataPoints", "Length"),
    QT_TRANSLATE_NOOP("MeasurementDataPoints", "Angle"),
    QT_TRANSLATE_NOOP("MeasurementDataPoints", "Area"),
    QT_TRANSLATE_NOOP("MeasurementDataPoints", "Perimeter"),
    QT_TRANSLATE_NOOP("MeasurementDataPoints", "Circularity"),
    QT_TRANSLATE_NOOP("MeasurementDataPoints", "Width"),
    QT_TRANSLATE_NOOP("MeasurementDataPoints", "Height"),
    QT_TRANSLATE_NOOP("MeasurementDataPoints", "Gray Value"),
    QT_TRANSLATE_NOOP("MeasurementDataPoints", "Integrated Density"),
    QT_TRANSLATE_NOOP("MeasurementDataPoints", "Histogram"),
};

uint32_t parseMask(const QJsonValue& value, uint32_t fallback)
{
    const int mask = value.toInt(-1);
    return mask >= 0 && uint32_t(mask) <= kAllMeasurementPoints ? uint32_t(mask) : fallback;
}

} // namespace

QString measurementColumnName(int column)
{
    return column >= 0 && column < kMeasurementColumns ? text(kNames[column]) : QString();
}

MeasurementPointSettings MeasurementPointSettings::load()
{
    MeasurementPointSettings settings;
    QFile file(settingsPath());
    if (!file.open(QIODevice::ReadOnly) || file.size() > 256 * 1024) {
        return settings;
    }
    const QJsonObject data = QJsonDocument::fromJson(file.readAll()).object();
    settings.enabled = parseMask(data.value(QStringLiteral("enabled")), kAllMeasurementPoints);
    const QJsonObject presets = data.value(QStringLiteral("presets")).toObject();
    for (auto it = presets.constBegin(); it != presets.constEnd(); ++it) {
        const uint32_t mask = parseMask(it.value(), kAllMeasurementPoints + 1);
        if (mask <= kAllMeasurementPoints && !it.key().trimmed().isEmpty()) {
            settings.presets.insert(it.key(), mask);
        }
    }
    const QString name = data.value(QStringLiteral("presetName")).toString();
    if (settings.presets.value(name, kAllMeasurementPoints + 1) == settings.enabled) {
        settings.presetName = name;
    }
    return settings;
}

bool MeasurementPointSettings::save() const
{
    const QString path = settingsPath();
    if (!QDir().mkpath(QFileInfo(path).absolutePath())) {
        return false;
    }
    QJsonObject savedPresets;
    for (auto it = presets.constBegin(); it != presets.constEnd(); ++it) {
        savedPresets.insert(it.key(), int(it.value()));
    }
    const QJsonObject data{{QStringLiteral("enabled"), int(enabled)},
                           {QStringLiteral("presets"), savedPresets},
                           {QStringLiteral("presetName"), presetName}};
    const QByteArray bytes = QJsonDocument(data).toJson(QJsonDocument::Compact);
    QSaveFile file(path);
    return file.open(QIODevice::WriteOnly) && file.write(bytes) == bytes.size() && file.commit();
}

bool MeasurementPointSettings::edit(QWidget* parent)
{
    MeasurementPointSettings draft = *this;
    QDialog dialog(parent);
    dialog.setObjectName(QStringLiteral("measurementDataPoints"));
    dialog.setWindowTitle(text(QT_TRANSLATE_NOOP("MeasurementDataPoints", "Select Data Points")));
    auto* layout = new QVBoxLayout(&dialog);
    auto* presets = new QComboBox(&dialog);
    presets->setObjectName(QStringLiteral("measurementPointPreset"));
    layout->addWidget(presets);
    std::array<QCheckBox*, kMeasurementColumns> checks{};
    const auto addGroup = [&](const char* title, int start, int end) {
        auto* group = new QGroupBox(text(title), &dialog);
        auto* grid = new QGridLayout(group);
        for (int i = start; i < end; ++i) {
            auto* box = new QCheckBox(measurementColumnName(i), group);
            box->setObjectName(QStringLiteral("measurementPoint%1").arg(i));
            grid->addWidget(box, (i - start) / 3, (i - start) % 3);
            checks[i] = box;
        }
        layout->addWidget(group);
    };
    addGroup(QT_TRANSLATE_NOOP("MeasurementDataPoints", "Common"), 0, 7);
    addGroup(QT_TRANSLATE_NOOP("MeasurementDataPoints", "Count"), 7, 8);
    addGroup(QT_TRANSLATE_NOOP("MeasurementDataPoints", "Ruler"), 8, 10);
    addGroup(QT_TRANSLATE_NOOP("MeasurementDataPoints", "Selection"), 10, kMeasurementColumns);

    auto* buttons = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel, &dialog);
    auto* saveAs = buttons->addButton(text(QT_TRANSLATE_NOOP("MeasurementDataPoints", "Save Preset…")),
                                      QDialogButtonBox::ActionRole);
    auto* update = buttons->addButton(text(QT_TRANSLATE_NOOP("MeasurementDataPoints", "Update Preset")),
                                      QDialogButtonBox::ActionRole);
    auto* remove = buttons->addButton(text(QT_TRANSLATE_NOOP("MeasurementDataPoints", "Delete Preset")),
                                      QDialogButtonBox::ActionRole);
    saveAs->setObjectName(QStringLiteral("measurementSavePreset"));
    update->setObjectName(QStringLiteral("measurementUpdatePreset"));
    remove->setObjectName(QStringLiteral("measurementDeletePreset"));
    layout->addWidget(buttons);

    const auto checkPoints = [&](uint32_t mask) {
        for (int i = 0; i < kMeasurementColumns; ++i) {
            checks[i]->setChecked((mask & (1u << i)) != 0);
        }
    };
    const auto checkedPoints = [&] {
        uint32_t mask = 0;
        for (int i = 0; i < kMeasurementColumns; ++i) {
            if (checks[i]->isChecked()) {
                mask |= 1u << i;
            }
        }
        return mask;
    };
    const auto updateButtons = [&] {
        update->setEnabled(presets->currentIndex() > 0);
        remove->setEnabled(presets->currentIndex() > 0);
    };
    const auto reload = [&](const QString& name) {
        const QSignalBlocker block(presets);
        presets->clear();
        presets->addItem(text(QT_TRANSLATE_NOOP("MeasurementDataPoints", "Custom")), QString());
        for (auto it = draft.presets.constBegin(); it != draft.presets.constEnd(); ++it) {
            presets->addItem(it.key(), it.key());
        }
        presets->setCurrentIndex(qMax(0, presets->findData(name)));
        updateButtons();
    };
    reload(draft.presetName);
    checkPoints(draft.enabled);
    QObject::connect(presets, &QComboBox::currentIndexChanged, &dialog, [&](int index) {
        if (index > 0) {
            checkPoints(draft.presets.value(presets->currentData().toString()));
        }
        updateButtons();
    });
    QObject::connect(saveAs, &QPushButton::clicked, &dialog, [&] {
        bool ok = false;
        const QString name = QInputDialog::getText(
            &dialog, saveAs->text(), text(QT_TRANSLATE_NOOP("MeasurementDataPoints", "Name")),
            QLineEdit::Normal, QString(), &ok).trimmed();
        if (ok && !name.isEmpty() && name.size() <= 128 && !draft.presets.contains(name)
            && draft.presets.size() < 128) {
            draft.presets.insert(name, checkedPoints());
            reload(name);
        }
    });
    QObject::connect(update, &QPushButton::clicked, &dialog, [&] {
        draft.presets[presets->currentData().toString()] = checkedPoints();
    });
    QObject::connect(remove, &QPushButton::clicked, &dialog, [&] {
        draft.presets.remove(presets->currentData().toString());
        reload({});
    });
    QObject::connect(buttons, &QDialogButtonBox::accepted, &dialog, &QDialog::accept);
    QObject::connect(buttons, &QDialogButtonBox::rejected, &dialog, &QDialog::reject);
    if (dialog.exec() != QDialog::Accepted) {
        return false;
    }
    draft.enabled = checkedPoints();
    const QString name = presets->currentData().toString();
    draft.presetName = draft.presets.value(name, kAllMeasurementPoints + 1) == draft.enabled
        ? name : QString();
    *this = std::move(draft);
    return true;
}

} // namespace pictura
