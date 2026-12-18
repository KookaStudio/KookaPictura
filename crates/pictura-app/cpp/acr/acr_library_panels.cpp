#include "acr_library_panels.h"
#include "acr_settings.h"

#include <QtWidgets/QHBoxLayout>
#include <QtWidgets/QLabel>
#include <QtWidgets/QListWidget>
#include <QtWidgets/QPushButton>
#include <QtWidgets/QVBoxLayout>

namespace pictura {

namespace {

struct AcrPreset {
    QString name;
    void (*apply)(AcrSettings& settings);
};

void applyDefault(AcrSettings& settings)
{
    settings.clear();
}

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
        {QStringLiteral("Default"), applyDefault},
        {QStringLiteral("Natural"), applyNatural},
        {QStringLiteral("Landscape"), applyLandscape},
        {QStringLiteral("Portrait"), applyPortrait},
        {QStringLiteral("Black & White"), applyBlackAndWhite},
        {QStringLiteral("Punch"), applyPunch},
        {QStringLiteral("Dramatic"), applyDramatic},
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
    connect(list_, &QListWidget::itemClicked, this,
            [this](QListWidgetItem* item) { applyPreset(item->text()); });
    connect(list_, &QListWidget::itemActivated, this,
            [this](QListWidgetItem* item) { applyPreset(item->text()); });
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
    auto* hint = new QLabel(tr("Save the current settings, then click a snapshot to restore it."),
                            this);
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
    const QString label = name.trimmed().isEmpty() ? tr("Snapshot %1").arg(nextNumber_++)
                                                     : name.trimmed();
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
