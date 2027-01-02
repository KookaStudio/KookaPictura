#include "acr_library_panels.h"
#include "acr_settings.h"
#include "../api/document_bridge.h"
#include "../raw_workflow.h"
#include <QJsonArray>
#include <QCryptographicHash>
#include <QInputDialog>
#include <QFileInfo>
#include <QDir>

#include <QtCore/QFile>
#include <QtCore/QJsonDocument>
#include <QtCore/QJsonObject>
#include <QtCore/QSaveFile>
#include <QtWidgets/QFileDialog>
#include <QtWidgets/QHBoxLayout>
#include <QtWidgets/QMessageBox>
#include <QtWidgets/QLabel>
#include <QtWidgets/QListWidget>
#include <QtWidgets/QPushButton>
#include <QtWidgets/QVBoxLayout>

namespace pictura {

namespace {

constexpr qint64 kMaxPresetBytes = 1024 * 1024;

struct AcrPreset {
    QString name;
    void (*apply)(AcrSettings& settings);
};

void applyDefault(AcrSettings& settings) { settings.clear(); }

void applyNatural(AcrSettings& settings)
{
    settings.setInt(acr::Contrast, 5);
    settings.setInt(acr::Highlights, -10);
    settings.setInt(acr::Shadows, 10);
    settings.setInt(acr::Clarity, 5);
    settings.setInt(acr::Vibrance, 10);
}

void applyLandscape(AcrSettings& settings)
{
    settings.setInt(acr::Contrast, 15);
    settings.setInt(acr::Highlights, -20);
    settings.setInt(acr::Shadows, 15);
    settings.setInt(acr::Whites, 5);
    settings.setInt(acr::Clarity, 15);
    settings.setInt(acr::Vibrance, 20);
    settings.setInt(acr::Saturation, 5);
    settings.setInt(acr::Dehaze, 10);
    settings.setInt(acr::SharpenAmount, 35);
}

void applyPortrait(AcrSettings& settings)
{
    settings.setInt(acr::Contrast, 8);
    settings.setInt(acr::Highlights, -10);
    settings.setInt(acr::Shadows, 10);
    settings.setInt(acr::Clarity, -5);
    settings.setInt(acr::Vibrance, 12);
    settings.setInt(acr::SharpenAmount, 20);
    settings.setInt(acr::NoiseLuminance, 10);
}

void applyBlackAndWhite(AcrSettings& settings)
{
    settings.setBool(acr::GrayScale, true);
    settings.setInt(acr::Contrast, 20);
    settings.setInt(acr::Clarity, 10);
    settings.setInt(acr::GrainAmount, 15);
    settings.setInt(acr::GrainSize, 25);
    settings.setInt(acr::GrainFrequency, 50);
}

void applyPunch(AcrSettings& settings)
{
    settings.setInt(acr::Contrast, 25);
    settings.setInt(acr::Clarity, 20);
    settings.setInt(acr::Vibrance, 30);
    settings.setInt(acr::Saturation, 10);
    settings.setInt(acr::Whites, 10);
    settings.setInt(acr::Blacks, -10);
    settings.setInt(acr::SharpenAmount, 40);
}

void applyDramatic(AcrSettings& settings)
{
    settings.setInt(acr::Contrast, 30);
    settings.setInt(acr::Highlights, -25);
    settings.setInt(acr::Shadows, -15);
    settings.setInt(acr::Clarity, 25);
    settings.setInt(acr::Dehaze, 20);
    settings.setInt(acr::Vibrance, 15);
    settings.setInt(acr::Blacks, -15);
}

const QList<AcrPreset>& builtinPresets()
{
    static const QList<AcrPreset> presets = {
        { QStringLiteral("Default"), applyDefault },
        { QStringLiteral("Natural"), applyNatural },
        { QStringLiteral("Landscape"), applyLandscape },
        { QStringLiteral("Portrait"), applyPortrait },
        { QStringLiteral("Black & White"), applyBlackAndWhite },
        { QStringLiteral("Punch"), applyPunch },
        { QStringLiteral("Dramatic"), applyDramatic },
    };
    return presets;
}

} // namespace

AcrPresetsPanel::AcrPresetsPanel(AcrSettings* settings, QWidget* parent)
    : AcrPanel(settings, parent)
{
    auto* column = new QVBoxLayout(this);
    column->setContentsMargins(0, 0, 0, 0);
    auto* hint = new QLabel(tr("Select a preset to apply its settings."), this);
    hint->setWordWrap(true);
    column->addWidget(hint);
    list_ = new QListWidget(this);
    list_->setObjectName(QStringLiteral("acrPresetsList"));
    for (const AcrPreset& preset : builtinPresets()) {
        list_->addItem(preset.name);
    }
    column->addWidget(list_, 1);
    auto* actions = new QHBoxLayout;
    auto* apply = new QPushButton(tr("Apply"), this);
    apply->setObjectName(QStringLiteral("acrApplyPreset"));
    apply->setEnabled(false);
    auto* save = new QPushButton(tr("Save…"), this);
    save->setObjectName(QStringLiteral("acrSavePreset"));
    auto* load = new QPushButton(tr("Load…"), this);
    load->setObjectName(QStringLiteral("acrLoadPreset"));
    for (auto* button : { apply, save, load }) {
        button->setAutoDefault(false);
        actions->addWidget(button);
    }
    column->addLayout(actions);
    connect(list_, &QListWidget::currentRowChanged, apply, [apply](int row) { apply->setEnabled(row >= 0); });
    connect(apply, &QPushButton::clicked, this, [this] {
        if (const auto* item = list_->currentItem()) {
            applyPreset(item->text());
        }
    });
    const auto filter = tr("Pictura Raw preset (*.praw);;Camera Raw settings (*.xmp)");
    connect(save, &QPushButton::clicked, this, [this, filter] {
        auto groups = chooseRawGroups(this);
        if (groups.isEmpty())
            return;
        QFileDialog dialog(this, tr("Save Pictura Raw Preset"), { }, filter);
        connect(&dialog, &QFileDialog::filterSelected, &dialog, [&dialog](const QString& name) {
            dialog.setDefaultSuffix(name.contains("*.xmp") ? "xmp" : "praw");
        });
        dialog.setAcceptMode(QFileDialog::AcceptSave);
        dialog.setDefaultSuffix(QStringLiteral("praw"));
        if (dialog.exec() == QDialog::Accepted && !savePreset(dialog.selectedFiles().first(), groups)) {
            QMessageBox::warning(this, tr("Pictura Raw"), tr("Could not save this preset."));
        }
    });
    connect(load, &QPushButton::clicked, this, [this, filter] {
        const auto path = QFileDialog::getOpenFileName(this, tr("Load Pictura Raw Preset"), { }, filter);
        if (!path.isEmpty() && !loadPreset(path)) {
            QMessageBox::warning(this, tr("Pictura Raw"), tr("Could not read this Pictura Raw preset."));
        }
    });
    connect(
        list_, &QListWidget::itemClicked, this, [this](QListWidgetItem* item) { applyPreset(item->text()); });
    connect(list_, &QListWidget::itemActivated, this,
        [this](QListWidgetItem* item) { applyPreset(item->text()); });
}

bool AcrPresetsPanel::savePreset(const QString& path, const QSet<int>& groups) const
{
    AcrSettings subset;
    if (groups.isEmpty())
        subset = *settings_;
    else
        copyRawGroups(subset, *settings_, groups);
    if (!subset.validPresetValues())
        return false;
    QJsonArray fields;
    for (int id : groups)
        fields.append(id);
    const QJsonObject preset { { "picturaRawVersion", 1 }, { "settings", subset.encode() },
        { "groups", fields } };
    const auto bytes = path.endsWith(".xmp", Qt::CaseInsensitive)
        ? raw_preset_to_xmp(subset.encode()).toUtf8()
        : QJsonDocument(preset).toJson();
    if (bytes.isEmpty() || bytes.size() > kMaxPresetBytes)
        return false;
    QSaveFile file(path);
    return file.open(QIODevice::WriteOnly) && file.write(bytes) == bytes.size() && file.commit();
}

bool AcrPresetsPanel::loadPreset(const QString& path)
{
    QFile file(path);
    if (!file.open(QIODevice::ReadOnly)) {
        return false;
    }
    const auto bytes = file.read(kMaxPresetBytes + 1);
    if (bytes.size() > kMaxPresetBytes) {
        return false;
    }
    if (file.error() != QFileDevice::NoError)
        return false;
    if (path.endsWith(".xmp", Qt::CaseInsensitive)) {
        const auto text = raw_preset_from_xmp(QString::fromUtf8(bytes));
        if (text.isEmpty())
            return false;
        const auto decoded = AcrSettings::decode(text);
        if (!decoded.validPresetValues())
            return false;
        for (const auto& key : decoded.keys())
            settings_->setRaw(key, decoded.raw(key));
        list_->setCurrentRow(-1);
        emit settingsReplaced();
        return true;
    }
    const auto preset = QJsonDocument::fromJson(bytes).object();
    const auto text = preset.value(QStringLiteral("settings"));
    if (file.error() != QFileDevice::NoError || preset.value(QStringLiteral("picturaRawVersion")).toInt() != 1
        || !text.isString()) {
        return false;
    }
    // The bridge decoder tolerates broken segments. Our own files must round-trip exactly.
    const auto decoded = AcrSettings::decode(text.toString());
    if (decoded.encode() != text.toString() || !decoded.validPresetValues()) {
        return false;
    }
    QSet<int> groups;
    if (preset.contains("groups") && !preset.value("groups").isArray())
        return false;
    for (const auto& group : preset.value("groups").toArray()) {
        if (group.toInt(-1) < 0 || group.toInt() > 8)
            return false;
        groups.insert(group.toInt());
    }
    if (groups.isEmpty())
        *settings_ = decoded;
    else
        copyRawGroups(*settings_, decoded, groups);
    list_->setCurrentRow(-1);
    emit settingsReplaced();
    return true;
}

QStringList AcrPresetsPanel::presetNames() const
{
    QStringList names;
    for (const AcrPreset& preset : builtinPresets()) {
        names.append(preset.name);
    }
    return names;
}

bool AcrPresetsPanel::applyPreset(const QString& name)
{
    for (const AcrPreset& preset : builtinPresets()) {
        if (preset.name == name) {
            preset.apply(*settings_);
            emit settingsReplaced();
            return true;
        }
    }
    return false;
}

AcrSnapshotsPanel::AcrSnapshotsPanel(AcrSettings* settings, QWidget* parent)
    : AcrPanel(settings, parent)
{
    auto* column = new QVBoxLayout(this);
    column->setContentsMargins(0, 0, 0, 0);
    auto* hint = new QLabel(tr("Save the current settings, then click a snapshot to restore it."), this);
    hint->setWordWrap(true);
    column->addWidget(hint);
    list_ = new QListWidget(this);
    list_->setObjectName(QStringLiteral("acrSnapshotsList"));
    column->addWidget(list_, 1);

    auto* buttons = new QHBoxLayout;
    save_ = new QPushButton(tr("New Snapshot"), this);
    save_->setObjectName(QStringLiteral("acrSaveSnapshot"));
    delete_ = new QPushButton(tr("Delete"), this);
    delete_->setObjectName(QStringLiteral("acrDeleteSnapshot"));
    buttons->addWidget(save_);
    buttons->addWidget(delete_);
    buttons->addStretch(1);
    column->addLayout(buttons);

    auto* edit = new QHBoxLayout;
    auto* rename = new QPushButton(tr("Rename…"), this);
    auto* update = new QPushButton(tr("Update"), this);
    edit->addWidget(rename);
    edit->addWidget(update);
    edit->addStretch();
    column->addLayout(edit);
    connect(rename, &QPushButton::clicked, this, [this] {
        int row = list_->currentRow();
        if (row >= 0)
            renameSnapshot(row,
                QInputDialog::getText(
                    this, tr("Rename Snapshot"), tr("Name"), QLineEdit::Normal, names_.at(row)));
    });
    connect(update, &QPushButton::clicked, this, [this] { updateSnapshot(list_->currentRow()); });
    connect(save_, &QPushButton::clicked, this, [this]() { saveSnapshot(); });
    connect(delete_, &QPushButton::clicked, this, [this]() {
        const int row = list_->currentRow();
        if (row < 0 || row >= names_.size()) {
            return;
        }
        names_.removeAt(row);
        encodings_.removeAt(row);
        refreshList();
    });
    connect(list_, &QListWidget::itemClicked, this,
        [this](QListWidgetItem* item) { restoreSnapshot(list_->row(item)); });
    connect(list_, &QListWidget::itemActivated, this,
        [this](QListWidgetItem* item) { restoreSnapshot(list_->row(item)); });
}

QString AcrSnapshotsPanel::saveSnapshot(const QString& name)
{
    const QString label = name.trimmed().isEmpty() ? tr("Snapshot %1").arg(nextNumber_++) : name.trimmed();
    names_.append(label);
    encodings_.append(settings_->encode());
    refreshList();
    return label;
}

bool AcrSnapshotsPanel::restoreSnapshot(int index)
{
    if (index < 0 || index >= encodings_.size()) {
        return false;
    }
    *settings_ = AcrSettings::decode(encodings_.at(index));
    emit settingsReplaced();
    return true;
}

void AcrSnapshotsPanel::renameSnapshot(int index, const QString& name)
{
    if (index < 0 || index >= names_.size() || name.trimmed().isEmpty())
        return;
    names_[index] = name.trimmed();
    list_->item(index)->setText(names_.at(index));
}

void AcrSnapshotsPanel::updateSnapshot(int index)
{
    if (index >= 0 && index < encodings_.size())
        encodings_[index] = settings_->encode();
}

QByteArray AcrSnapshotsPanel::serialize() const
{
    QJsonArray snapshots;
    for (int i = 0; i < names_.size(); ++i)
        snapshots.append(QJsonArray { names_.at(i), encodings_.at(i) });
    return QJsonDocument(snapshots).toJson(QJsonDocument::Compact);
}

void AcrSnapshotsPanel::deserialize(const QByteArray& data)
{
    names_.clear();
    encodings_.clear();
    for (const auto& row : QJsonDocument::fromJson(data).array()) {
        const auto pair = row.toArray();
        if (pair.size() != 2 || !pair.at(0).isString() || !pair.at(1).isString())
            continue;
        names_ << pair.at(0).toString();
        encodings_ << pair.at(1).toString();
    }
    nextNumber_ = names_.size() + 1;
    refreshList();
}

static QString snapshotKey(const QString& path)
{
    const auto info = QFileInfo(path);
    auto source = info.canonicalFilePath();
    if (source.isEmpty())
        source = info.absoluteFilePath();
    return "PicturaRaw/snapshots/"
        + QString::fromLatin1(QCryptographicHash::hash(source.toUtf8(), QCryptographicHash::Sha256).toHex());
}

void AcrSnapshotsPanel::persist(const QString& path) const
{
    if (path.isEmpty())
        return;
    if (names_.isEmpty())
        rawPreferences().remove(snapshotKey(path));
    else
        rawPreferences().setValue(snapshotKey(path), serialize());
}

void AcrSnapshotsPanel::load(const QString& path)
{
    deserialize(path.isEmpty() ? QByteArray() : rawPreferences().value(snapshotKey(path)).toByteArray());
}

void AcrSnapshotsPanel::refreshList()
{
    list_->blockSignals(true);
    list_->clear();
    for (const QString& name : names_) {
        list_->addItem(name);
    }
    if (!names_.isEmpty()) {
        list_->setCurrentRow(names_.size() - 1);
    }
    list_->blockSignals(false);
}

} // namespace pictura

#include "moc_acr_library_panels.cpp"
