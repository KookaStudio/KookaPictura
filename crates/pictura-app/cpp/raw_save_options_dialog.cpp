#include "raw_save_options_dialog.h"

#include "busy_job.h"

#include "api/document_bridge.h"

#include <QtCore/QDir>
#include <QtCore/QFileInfo>
#include <QtWidgets/QCheckBox>
#include <QSpinBox>
#include <QRegularExpression>
#include <QtWidgets/QComboBox>
#include <QtWidgets/QDialogButtonBox>
#include <QtWidgets/QFileDialog>
#include <QtWidgets/QFormLayout>
#include <QtWidgets/QGroupBox>
#include <QtWidgets/QHBoxLayout>
#include <QtWidgets/QLabel>
#include <QtWidgets/QLineEdit>
#include <QtWidgets/QMessageBox>
#include <QtWidgets/QPushButton>
#include <QtWidgets/QVBoxLayout>

namespace pictura {

RawSaveOptionsDialog::RawSaveOptionsDialog(const QString& defaultPath, QWidget* parent, int count)
    : QDialog(parent)
    , count_(count)
{
    setObjectName(QStringLiteral("rawSaveOptionsDialog"));
    setWindowTitle(tr("Save Options"));
    const QFileInfo info(defaultPath);

    auto* destination = new QGroupBox(tr("Destination"), this);
    auto* destinationRow = new QHBoxLayout(destination);
    folder_ = new QLineEdit(QDir::toNativeSeparators(info.absolutePath()), destination);
    folder_->setObjectName(QStringLiteral("rawSaveFolder"));
    auto* browse = new QPushButton(tr("Select Folder…"), destination);
    connect(browse, &QPushButton::clicked, this, [this] {
        const QString dir = QFileDialog::getExistingDirectory(this, tr("Select Folder"), folder_->text());
        if (!dir.isEmpty()) {
            folder_->setText(QDir::toNativeSeparators(dir));
        }
    });
    destinationRow->addWidget(folder_, 1);
    destinationRow->addWidget(browse);

    auto* naming = new QGroupBox(tr("File Naming"), this);
    auto* namingForm = new QFormLayout(naming);
    name_ = new QLineEdit(info.fileName(), naming);
    name_->setObjectName(QStringLiteral("rawSaveName"));
    namingForm->addRow(tr("File Name:"), name_);

    sequence_ = new QSpinBox(naming);
    sequence_->setObjectName("rawSequence");
    sequence_->setRange(1, 999999);
    if (count_ > 1)
        namingForm->addRow(tr("Start number"), sequence_);
    else
        sequence_->hide();
    format_ = new QComboBox(naming);
    format_->setObjectName("rawFormat");
    format_->addItem("DNG", "dng");
    format_->addItem("JPEG (8-bit)", "jpg");
    format_->addItem("TIFF", "tif");
    format_->addItem("Photoshop", "psd");
    namingForm->addRow(tr("Format"), format_);
    auto* format = new QGroupBox(tr("Format: Digital Negative"), this);
    auto* formatForm = new QFormLayout(format);
    compatibility_ = new QComboBox(format);
    compatibility_->setObjectName(QStringLiteral("rawSaveCompatibility"));
    compatibility_->addItems({ tr("Camera Raw 2.4 and later"), tr("Camera Raw 4.1 and later"),
        tr("Camera Raw 4.6 and later"), tr("Camera Raw 5.4 and later"), tr("Camera Raw 6.6 and later") });
    compatibility_->setCurrentIndex(kCameraRaw66);
    formatForm->addRow(tr("Compatibility:"), compatibility_);
    preview_ = new QComboBox(format);
    preview_->setObjectName(QStringLiteral("rawSavePreview"));
    preview_->addItems({ tr("None"), tr("Medium Size"), tr("Full Size") });
    preview_->setCurrentIndex(1);
    formatForm->addRow(tr("JPEG Preview:"), preview_);
    embedOriginal_ = new QCheckBox(tr("Embed Original Raw File"), format);
    embedOriginal_->setObjectName(QStringLiteral("rawSaveEmbedOriginal"));
    formatForm->addRow(embedOriginal_);
    linear_ = new QCheckBox(tr("Convert to Linear Image"), format);
    linear_->setObjectName(QStringLiteral("rawSaveLinear"));
    formatForm->addRow(linear_);
    // CS6 offers only Preserve Pixel Count; lossy DNGs are DNG 1.4 (#1796).
    lossy_ = new QCheckBox(tr("Use Lossy Compression"), format);
    lossy_->setObjectName(QStringLiteral("rawSaveLossy"));
    formatForm->addRow(lossy_);
    const auto gateLossy = [this](int index) {
        const bool allowed = index == kCameraRaw66;
        if (!allowed) {
            lossy_->setChecked(false);
        }
        lossy_->setEnabled(allowed);
    };
    connect(compatibility_, &QComboBox::currentIndexChanged, this, gateLossy);
    gateLossy(compatibility_->currentIndex());

    connect(format_, &QComboBox::currentIndexChanged, this, [this, format] {
        format->setEnabled(dng());
        name_->setText(QFileInfo(name_->text()).completeBaseName() + "." + format_->currentData().toString());
    });
    auto* buttons = new QDialogButtonBox(QDialogButtonBox::Cancel, this);
    auto* save = buttons->addButton(tr("Save"), QDialogButtonBox::AcceptRole);
    save->setObjectName(QStringLiteral("rawSaveButton"));
    save->setDefault(true);
    connect(buttons, &QDialogButtonBox::accepted, this, &QDialog::accept);
    connect(buttons, &QDialogButtonBox::rejected, this, &QDialog::reject);
    connect(name_, &QLineEdit::textChanged, this,
        [save](const QString& text) { save->setEnabled(!text.trimmed().isEmpty()); });

    auto* layout = new QVBoxLayout(this);
    layout->addWidget(destination);
    layout->addWidget(naming);
    layout->addWidget(format);
    layout->addWidget(buttons);
}

bool RawSaveOptionsDialog::dng() const { return format_->currentData().toString() == "dng"; }
void RawSaveOptionsDialog::setRenderedOnly()
{
    if (dng())
        format_->setCurrentIndex(2);
    format_->removeItem(format_->findData("dng"));
}

QString RawSaveOptionsDialog::targetPath(int index) const
{
    QString name = name_->text().trimmed();
    name.remove(QRegularExpression("\\.(dng|jpe?g|tiff?|psd)$", QRegularExpression::CaseInsensitiveOption));
    if (name.isEmpty() || QFileInfo(name).fileName() != name || folder_->text().trimmed().isEmpty())
        return { };
    if (count_ > 1)
        name += QStringLiteral("-%1").arg(sequence_->value() + index, 3, 10, QLatin1Char('0'));
    name += "." + format_->currentData().toString();
    return QDir(QDir::fromNativeSeparators(folder_->text().trimmed())).filePath(name);
}

bool RawSaveOptionsDialog::safeTargets(const QStringList& paths) const
{
    for (int i = 0; i < count_; ++i) {
        auto target = targetPath(i);
        const QFileInfo info(target);
        if (target.isEmpty() || !info.dir().exists() || info.isSymLink() || (info.exists() && !info.isFile()))
            return false;
        // Two missing files may compare equal through their empty canonical paths.
        // Resolve the directory separately so even a missing source remains protected.
        const auto directory = info.dir().canonicalPath();
        if (directory.isEmpty())
            return false;
        for (const auto& path : paths) {
            const QFileInfo source(path);
            if ((info.exists() && source.exists() && info == source)
                || (info.fileName() == source.fileName()
                    && directory == source.dir().canonicalPath()))
                return false;
        }
    }
    return true;
}

int RawSaveOptionsDialog::compatibility() const { return compatibility_->currentIndex(); }
int RawSaveOptionsDialog::preview() const { return preview_->currentIndex(); }
bool RawSaveOptionsDialog::embedOriginal() const { return embedOriginal_->isChecked(); }
bool RawSaveOptionsDialog::linear() const { return linear_->isChecked(); }
bool RawSaveOptionsDialog::lossy() const { return lossy_->isChecked(); }

QString runRawSettingsUpdate(
    QWidget* parent, PictureView* view, const QString& settings, RawSettingsAction action)
{
    const QString title = QObject::tr("Camera Raw Settings");
    if (!raw_start_settings_update(*view, settings, static_cast<int>(action))) {
        return QStringLiteral("error:") + QObject::tr("a raw update could not be started");
    }
    runCancellableJob(
        parent, title, QObject::tr("Updating Camera Raw file…"), [] { return true; },
        [view] { return raw_save_dng_running(*view); }, [view] { return raw_save_dng_progress(*view); },
        [view] { raw_save_dng_cancel(*view); }, [] { return true; });
    return raw_save_dng_finish(*view);
}

QString saveRawTarget(QWidget* parent, PictureView* view, const QString& settings,
    const std::function<bool(QDialog&)>& runDialog, const RawSaveOptionsDialog& options, int index,
    bool& saved)
{
    saved = false;
    const auto target = options.targetPath(index);
    const QString name = QFileInfo(target).fileName();
    if (QFileInfo::exists(target)) {
        QMessageBox replace(QMessageBox::Question, QObject::tr("Save Image"),
            QObject::tr("%1 already exists. Do you want to replace it?").arg(name),
            QMessageBox::Yes | QMessageBox::No, parent);
        replace.setObjectName(QStringLiteral("rawSaveReplace"));
        replace.setDefaultButton(QMessageBox::No);
        runDialog(replace);
        if (replace.clickedButton() != replace.button(QMessageBox::Yes)) {
            return { };
        }
    }
    if (!(options.dng() ? raw_save_dng_start(*view, target, settings, options.compatibility(),
                              options.preview(), options.embedOriginal(), options.linear(), options.lossy())
                        : raw_save_rendered_start(*view, target, settings))) {
        return QObject::tr("%1 was not saved: a save is already running.").arg(name);
    }
    runCancellableJob(
        parent, QObject::tr("Save Image"), QObject::tr("Saving %1…").arg(name), [] { return true; },
        [view] { return raw_save_dng_running(*view); }, [view] { return raw_save_dng_progress(*view); },
        [view] { raw_save_dng_cancel(*view); }, [] { return true; });
    const QString status = raw_save_dng_finish(*view);
    if (status == QStringLiteral("ok")) {
        saved = true;
        return QObject::tr("Saved %1.").arg(name);
    }
    if (status == QStringLiteral("cancelled")) {
        return QObject::tr("Save Image was cancelled; %1 was not written.").arg(name);
    }
    return QObject::tr("%1 was not saved: %2").arg(name, status.mid(QStringLiteral("error:").size()));
}

} // namespace pictura

#include "moc_raw_save_options_dialog.cpp"
