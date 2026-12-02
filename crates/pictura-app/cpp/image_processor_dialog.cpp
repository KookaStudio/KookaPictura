#include "image_processor_dialog.h"
#include "protected_output.h"

#include <QtCore/QFile>
#include <QtCore/QJsonDocument>
#include <QtCore/QJsonParseError>
#include <QtWidgets/QCheckBox>
#include <QtWidgets/QComboBox>
#include <QtWidgets/QDialogButtonBox>
#include <QtWidgets/QFileDialog>
#include <QtWidgets/QFormLayout>
#include <QtWidgets/QGroupBox>
#include <QtWidgets/QHBoxLayout>
#include <QtWidgets/QLineEdit>
#include <QtWidgets/QMessageBox>
#include <QtWidgets/QPushButton>
#include <QtWidgets/QSpinBox>
#include <QtWidgets/QVBoxLayout>

#include <utility>

namespace pictura {
namespace {

constexpr const char* checks[] = {"processorJpeg", "processorPsd", "processorTiff",
    "processorJpegResize", "processorPsdResize", "processorTiffResize", "processorSrgb",
    "processorCompatibility", "processorLzw", "processorAction", "processorIcc", "processorRawSettings"};
constexpr const char* integers[] = {"processorQuality", "processorJpegWidth", "processorJpegHeight",
    "processorPsdWidth", "processorPsdHeight", "processorTiffWidth", "processorTiffHeight"};
constexpr const char* texts[] = {"processorSourceFolder", "processorDestination", "processorCopyright"};

QCheckBox* addCheck(QFormLayout* form, QWidget* parent, const QString& label, const char* name)
{
    auto* box = new QCheckBox(label, parent);
    box->setObjectName(QLatin1String(name));
    form->addRow(box);
    return box;
}

void addSize(QFormLayout* form, QWidget* parent, const QString& label, const char* name)
{
    auto* spin = new QSpinBox(parent);
    spin->setObjectName(QLatin1String(name));
    spin->setRange(1, 1000000);
    form->addRow(label, spin);
}

void addFolder(QFormLayout* form, QWidget* parent, const QString& label, const char* name)
{
    auto* row = new QHBoxLayout;
    auto* line = new QLineEdit(parent);
    line->setObjectName(QLatin1String(name));
    auto* browse = new QPushButton(QObject::tr("Browse…"), parent);
    QObject::connect(browse, &QPushButton::clicked, parent, [parent, line] {
        const auto path = QFileDialog::getExistingDirectory(parent, QObject::tr("Choose folder"), line->text());
        if (!path.isEmpty()) line->setText(path);
    });
    row->addWidget(line);
    row->addWidget(browse);
    form->addRow(label, row);
}

} // namespace

ImageProcessorDialog::ImageProcessorDialog(QWidget* parent) : QDialog(parent)
{
    setWindowTitle(tr("Image Processor"));
    setObjectName(QStringLiteral("imageProcessorDialog"));
    auto* layout = new QVBoxLayout(this);
    auto* form = new QFormLayout;
    auto* source = new QComboBox(this);
    source->setObjectName(QStringLiteral("processorSource"));
    source->addItems({tr("Open Files"), tr("Folder")});
    form->addRow(tr("Source:"), source);
    addFolder(form, this, tr("Source folder:"), "processorSourceFolder");
    addFolder(form, this, tr("Save location:"), "processorDestination");
    addCheck(form, this, tr("Open First Image To Apply Settings"), "processorRawSettings");

    for (const auto& entry : {qMakePair("JPEG", "processorJpeg"), qMakePair("PSD", "processorPsd"), qMakePair("TIFF", "processorTiff")}) {
        addCheck(form, this, QString::fromLatin1(entry.first), entry.second);
        const QByteArray prefix(entry.second);
        addCheck(form, this, tr("Resize To Fit"), (prefix + "Resize").constData());
        addSize(form, this, tr("Width:"), (prefix + "Width").constData());
        addSize(form, this, tr("Height:"), (prefix + "Height").constData());
    }
    auto* quality = new QSpinBox(this);
    quality->setObjectName(QStringLiteral("processorQuality"));
    quality->setRange(0, 12);
    form->addRow(tr("JPEG Quality:"), quality);
    addCheck(form, this, tr("Convert Profile To sRGB"), "processorSrgb");
    addCheck(form, this, tr("Maximize Compatibility"), "processorCompatibility");
    addCheck(form, this, tr("LZW Compression"), "processorLzw");
    addCheck(form, this, tr("Run Action"), "processorAction");
    auto* set = new QComboBox(this);
    set->setObjectName(QStringLiteral("processorSet"));
    form->addRow(tr("Set:"), set);
    auto* action = new QComboBox(this);
    action->setObjectName(QStringLiteral("processorActionName"));
    form->addRow(tr("Action:"), action);
    auto* copyright = new QLineEdit(this);
    copyright->setObjectName(QStringLiteral("processorCopyright"));
    form->addRow(tr("Copyright Info:"), copyright);
    addCheck(form, this, tr("Include ICC Profile"), "processorIcc");
    layout->addLayout(form);

    auto* files = new QHBoxLayout;
    auto* save = new QPushButton(tr("Save Settings…"), this);
    auto* load = new QPushButton(tr("Load Settings…"), this);
    files->addWidget(save);
    files->addWidget(load);
    layout->addLayout(files);
    auto* buttons = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel, this);
    buttons->button(QDialogButtonBox::Ok)->setText(tr("Run"));
    buttons->button(QDialogButtonBox::Ok)->setEnabled(false);
    layout->addWidget(buttons);
    connect(buttons, &QDialogButtonBox::rejected, this, &QDialog::reject);
    connect(buttons, &QDialogButtonBox::accepted, this, [this] {
        if (!validateRun_) return;
        const QString error = validateRun_(settings());
        if (error.isEmpty()) accept();
        else QMessageBox::warning(this, windowTitle(), error);
    });
    connect(set, &QComboBox::currentIndexChanged, this, [this] { fillActions(); });
    connect(source, &QComboBox::currentIndexChanged, this, [this] { updateEnablement(); });
    for (const char* name : checks)
        connect(findChild<QCheckBox*>(name), &QCheckBox::toggled, this, [this] { updateEnablement(); });
    connect(save, &QPushButton::clicked, this, [this] {
        const auto path = QFileDialog::getSaveFileName(this, tr("Save Settings"), {}, tr("JSON (*.json)"));
        if (!path.isEmpty() && !saveSettings(path)) QMessageBox::warning(this, tr("Image Processor"), tr("Could not save settings."));
    });
    connect(load, &QPushButton::clicked, this, [this] {
        const auto path = QFileDialog::getOpenFileName(this, tr("Load Settings"), {}, tr("JSON (*.json)"));
        if (!path.isEmpty() && !loadSettings(path)) QMessageBox::warning(this, tr("Image Processor"), tr("Could not load settings."));
    });
    updateEnablement();
}

void ImageProcessorDialog::setActionLibrary(const ActionLibrary& library)
{
    library_ = library;
    auto* set = findChild<QComboBox*>("processorSet");
    set->clear();
    for (const auto& entry : library_) set->addItem(entry.first);
    fillActions();
}

void ImageProcessorDialog::setRunValidator(std::function<QString(const QJsonObject&)> validate)
{
    validateRun_ = std::move(validate);
    findChild<QDialogButtonBox*>()->button(QDialogButtonBox::Ok)->setEnabled(bool(validateRun_));
}

void ImageProcessorDialog::fillActions()
{
    auto* set = findChild<QComboBox*>("processorSet");
    auto* action = findChild<QComboBox*>("processorActionName");
    action->clear();
    if (set->currentIndex() >= 0 && set->currentIndex() < library_.size())
        action->addItems(library_.at(set->currentIndex()).second);
}

void ImageProcessorDialog::updateEnablement()
{
    const bool folder = findChild<QComboBox*>("processorSource")->currentIndex() == 1;
    findChild<QLineEdit*>("processorSourceFolder")->setEnabled(folder);
    findChild<QCheckBox*>("processorRawSettings")->setEnabled(folder);
    const bool action = findChild<QCheckBox*>("processorAction")->isChecked();
    findChild<QComboBox*>("processorSet")->setEnabled(action);
    findChild<QComboBox*>("processorActionName")->setEnabled(action);
    for (const char* name : {"processorJpeg", "processorPsd", "processorTiff"}) {
        const QByteArray prefix(name);
        const bool enabled = findChild<QCheckBox*>(name)->isChecked();
        auto* resize = findChild<QCheckBox*>(QString::fromLatin1(prefix + "Resize"));
        resize->setEnabled(enabled);
        for (const char* suffix : {"Width", "Height"})
            findChild<QSpinBox*>(QString::fromLatin1(prefix + suffix))->setEnabled(enabled && resize->isChecked());
    }
}

QJsonObject ImageProcessorDialog::settings() const
{
    QJsonObject result{{"version", 1}, {"source", findChild<QComboBox*>("processorSource")->currentIndex()},
        {"set", findChild<QComboBox*>("processorSet")->currentText()},
        {"action", findChild<QComboBox*>("processorActionName")->currentText()}};
    for (const char* name : checks) result[QLatin1String(name)] = findChild<QCheckBox*>(name)->isChecked();
    for (const char* name : integers) result[QLatin1String(name)] = findChild<QSpinBox*>(name)->value();
    for (const char* name : texts) result[QLatin1String(name)] = findChild<QLineEdit*>(name)->text();
    return result;
}

bool ImageProcessorDialog::setSettings(const QJsonObject& values)
{
    if (values.size() != settings().size() || values.value("version") != 1 || !values.value("source").isDouble()
        || (values.value("source").toDouble() != 0 && values.value("source").toDouble() != 1)
        || !values.value("set").isString() || !values.value("action").isString()) return false;
    for (const char* name : checks) if (!values.value(QLatin1String(name)).isBool()) return false;
    for (const char* name : texts) if (!values.value(QLatin1String(name)).isString()) return false;
    for (const char* name : integers) {
        const auto value = values.value(QLatin1String(name));
        const auto* spin = findChild<QSpinBox*>(name);
        if (!value.isDouble() || value.toDouble() != value.toInt(-1)
            || value.toInt() < spin->minimum() || value.toInt() > spin->maximum()) return false;
    }
    auto* set = findChild<QComboBox*>("processorSet");
    const QString setName = values.value("set").toString();
    const QString actionName = values.value("action").toString();
    const int setIndex = setName.isEmpty() ? -1 : set->findText(setName);
    if (!setName.isEmpty() && (setIndex < 0 || (!actionName.isEmpty() && !library_.at(setIndex).second.contains(actionName)))) return false;
    if (setName.isEmpty() && !actionName.isEmpty()) return false;
    findChild<QComboBox*>("processorSource")->setCurrentIndex(values.value("source").toInt());
    set->setCurrentIndex(setIndex);
    auto* action = findChild<QComboBox*>("processorActionName");
    action->setCurrentIndex(actionName.isEmpty() ? -1 : action->findText(actionName));
    for (const char* name : checks) findChild<QCheckBox*>(name)->setChecked(values.value(QLatin1String(name)).toBool());
    for (const char* name : integers) findChild<QSpinBox*>(name)->setValue(values.value(QLatin1String(name)).toInt());
    for (const char* name : texts) findChild<QLineEdit*>(name)->setText(values.value(QLatin1String(name)).toString());
    updateEnablement();
    return true;
}

bool ImageProcessorDialog::saveSettings(const QString& path) const
{
    ProtectedOutput file(path);
    const QByteArray bytes = QJsonDocument(settings()).toJson();
    return file.open(QIODevice::WriteOnly) && file.write(bytes) == bytes.size() && file.commit();
}

bool ImageProcessorDialog::loadSettings(const QString& path)
{
    QFile file(path);
    if (!file.open(QIODevice::ReadOnly)) return false;
    constexpr qint64 maxSettingsBytes = 1024 * 1024;
    if (file.size() > maxSettingsBytes) return false;
    const QByteArray bytes = file.read(maxSettingsBytes + 1);
    if (bytes.size() > maxSettingsBytes || file.error() != QFileDevice::NoError) return false;
    QJsonParseError error;
    const auto doc = QJsonDocument::fromJson(bytes, &error);
    return error.error == QJsonParseError::NoError && doc.isObject() && setSettings(doc.object());
}

} // namespace pictura
