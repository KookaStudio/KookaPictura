#include "web_photo_gallery.h"

#include "frame.h"
#include "api/engine_bridge.h"

#include <QtCore/QCoreApplication>
#include <QtCore/QDir>
#include <QtCore/QEventLoop>
#include <QtCore/QFileInfo>
#include <QtCore/QTimer>
#include <QtWidgets/QCheckBox>
#include <QtWidgets/QComboBox>
#include <QtWidgets/QDialog>
#include <QtWidgets/QDialogButtonBox>
#include <QtWidgets/QFileDialog>
#include <QtWidgets/QFormLayout>
#include <QtWidgets/QHBoxLayout>
#include <QtWidgets/QLineEdit>
#include <QtWidgets/QListWidget>
#include <QtWidgets/QMessageBox>
#include <QtWidgets/QProgressDialog>
#include <QtWidgets/QPushButton>
#include <QtWidgets/QSpinBox>
#include <QtWidgets/QVBoxLayout>

#include <functional>

namespace pictura {
namespace {

QString tr(const char* label) { return QCoreApplication::translate("WebPhotoGallery", label); }

QLineEdit* browseRow(QFormLayout& form, QWidget* parent, const QString& label,
                     const QString& name, const std::function<QString(const QString&)>& choose,
                     QPushButton** browseButton = nullptr)
{
    auto* layout = new QHBoxLayout;
    auto* field = new QLineEdit(parent);
    field->setObjectName(name);
    auto* browse = new QPushButton(tr("Browse…"), parent);
    layout->addWidget(field);
    layout->addWidget(browse);
    form.addRow(label, layout);
    if (browseButton) *browseButton = browse;
    QObject::connect(browse, &QPushButton::clicked, field, [field, choose] {
        const QString path = choose(field->text());
        if (!path.isEmpty()) field->setText(path);
    });
    return field;
}

QSpinBox* number(QFormLayout& form, QWidget* parent, const QString& label, const QString& name,
                 int maximum, int value)
{
    auto* field = new QSpinBox(parent);
    field->setObjectName(name);
    field->setRange(1, maximum);
    field->setValue(value);
    form.addRow(label, field);
    return field;
}

class GalleryDialog : public QDialog {
public:
    explicit GalleryDialog(QWidget* parent) : QDialog(parent)
    {
        setObjectName(QStringLiteral("webPhotoGallery"));
        setWindowTitle(tr("Web Photo Gallery"));
        setWindowModality(Qt::WindowModal);
        auto* body = new QVBoxLayout(this);
        auto* form = new QFormLayout;
        body->addLayout(form);

        sourceMode_ = new QComboBox(this);
        sourceMode_->setObjectName(QStringLiteral("webGallerySourceMode"));
        sourceMode_->addItems({tr("Files"), tr("Folder")});
        form->addRow(tr("Source"), sourceMode_);

        files_ = new QListWidget(this);
        files_->setObjectName(QStringLiteral("webGalleryFiles"));
        files_->setSelectionMode(QAbstractItemView::ExtendedSelection);
        files_->setDragDropMode(QAbstractItemView::InternalMove);
        form->addRow(tr("Photos"), files_);
        auto* buttons = new QHBoxLayout;
        auto* add = new QPushButton(tr("Add Files…"), this);
        auto* remove = new QPushButton(tr("Remove"), this);
        auto* up = new QPushButton(tr("Move Up"), this);
        up->setObjectName(QStringLiteral("webGalleryMoveUp"));
        auto* down = new QPushButton(tr("Move Down"), this);
        for (auto* button : {add, remove, up, down}) buttons->addWidget(button);
        form->addRow(buttons);
        connect(add, &QPushButton::clicked, this, [this] {
            const QStringList paths = QFileDialog::getOpenFileNames(
                this, tr("Select Photos"), {}, tr("Photos (*.jpg *.jpeg *.jpe *.png)"));
            for (const QString& path : paths) {
                if (files_->count() == 257) break;
                files_->addItem(path);
            }
        });
        connect(remove, &QPushButton::clicked, this, [this] {
            for (auto* item : files_->selectedItems()) delete item;
        });
        connect(up, &QPushButton::clicked, this, [this] { moveSource(-1); });
        connect(down, &QPushButton::clicked, this, [this] { moveSource(1); });

        QPushButton* browseFolder = nullptr;
        folder_ = browseRow(*form, this, tr("Photo folder"), QStringLiteral("webGalleryFolder"),
                            [this](const QString& start) {
                                return QFileDialog::getExistingDirectory(this, tr("Photo Folder"), start);
                            }, &browseFolder);
        connect(sourceMode_, &QComboBox::currentIndexChanged, this,
                [this, add, remove, up, down, browseFolder](int index) {
            const bool files = index == 0;
            files_->setEnabled(files);
            for (auto* button : {add, remove, up, down}) button->setEnabled(files);
            folder_->setEnabled(!files);
            browseFolder->setEnabled(!files);
        });
        folder_->setEnabled(false);
        browseFolder->setEnabled(false);

        destination_ = browseRow(*form, this, tr("New gallery folder"),
                                 QStringLiteral("webGalleryDestination"), [this](const QString& start) {
                                     const QString parent = QFileDialog::getExistingDirectory(
                                         this, tr("Choose Destination Parent"), QFileInfo(start).absolutePath());
                                     return parent.isEmpty() ? QString{} : QDir(parent).filePath(QStringLiteral("Photo Gallery"));
                                 });
        title_ = new QLineEdit(tr("Photo Gallery"), this);
        title_->setObjectName(QStringLiteral("webGalleryTitle"));
        subtitle_ = new QLineEdit(this);
        form->addRow(tr("Title"), title_);
        form->addRow(tr("Banner subtitle"), subtitle_);
        style_ = new QComboBox(this);
        style_->setObjectName(QStringLiteral("webGalleryStyle"));
        style_->addItems({tr("Grid"), tr("List")});
        form->addRow(tr("Style"), style_);
        extension_ = new QComboBox(this);
        extension_->setObjectName(QStringLiteral("webGalleryExtension"));
        extension_->addItems({QStringLiteral(".html"), QStringLiteral(".htm")});
        form->addRow(tr("HTML extension"), extension_);
        dimensions_ = new QCheckBox(tr("Include image dimensions in HTML"), this);
        dimensions_->setChecked(true);
        dimensions_->setObjectName(QStringLiteral("webGalleryDimensions"));
        form->addRow(dimensions_);
        large_ = number(*form, this, tr("Large image longest side (px)"), QStringLiteral("webGalleryLarge"), 4096, 1600);
        thumb_ = number(*form, this, tr("Thumbnail longest side (px)"), QStringLiteral("webGalleryThumbnail"), 1024, 240);
        quality_ = number(*form, this, tr("JPEG quality"), QStringLiteral("webGalleryQuality"), 100, 85);

        auto* actions = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel, this);
        actions->button(QDialogButtonBox::Ok)->setText(tr("Export"));
        body->addWidget(actions);
        connect(actions, &QDialogButtonBox::accepted, this, &GalleryDialog::accept);
        connect(actions, &QDialogButtonBox::rejected, this, &GalleryDialog::reject);
    }

    QStringList files() const
    {
        QStringList result;
        if (sourceMode_->currentIndex() == 0) {
            for (int i = 0; i < files_->count(); ++i) result.append(files_->item(i)->text());
        }
        return result;
    }

    GalleryConfig config() const
    {
        GalleryConfig out;
        out.folder = ::rust::String((sourceMode_->currentIndex() == 0 ? QString{} : folder_->text()).toStdString());
        out.destination = ::rust::String(QFileInfo(destination_->text()).absoluteFilePath().toStdString());
        out.title = ::rust::String(title_->text().toStdString());
        out.subtitle = ::rust::String(subtitle_->text().toStdString());
        out.list_style = style_->currentIndex() == 1;
        out.htm = extension_->currentIndex() == 1;
        out.dimensions = dimensions_->isChecked();
        out.large = static_cast<quint32>(large_->value());
        out.thumbnail = static_cast<quint32>(thumb_->value());
        out.quality = static_cast<quint8>(quality_->value());
        return out;
    }

private:
    void accept() override
    {
        QString error;
        if (sourceMode_->currentIndex() == 0 && (files_->count() == 0 || files_->count() > 256)) {
            error = tr("Choose between 1 and 256 photos.");
        } else if (sourceMode_->currentIndex() == 1 && !QFileInfo(folder_->text()).isDir()) {
            error = tr("Choose an existing folder of photos.");
        } else if (destination_->text().trimmed().isEmpty()) {
            error = tr("Enter the path for a new gallery folder.");
        } else if (thumb_->value() > large_->value()) {
            error = tr("The thumbnail cannot be larger than the large image.");
        } else if (title_->text().toUcs4().size() > 256 || subtitle_->text().toUcs4().size() > 256) {
            error = tr("The title and subtitle can contain at most 256 characters each.");
        }
        if (error.isEmpty() && sourceMode_->currentIndex() == 0) {
            for (const QString& path : files()) {
                const QFileInfo file(path);
                const QString extension = file.suffix().toLower();
                if (!file.isFile() || file.isSymLink()
                    || (extension != QLatin1String("jpg") && extension != QLatin1String("jpeg")
                        && extension != QLatin1String("jpe") && extension != QLatin1String("png"))) {
                    error = tr("Choose a regular JPEG or PNG file: %1").arg(file.fileName());
                    break;
                }
            }
        }
        if (!error.isEmpty()) {
            QMessageBox::warning(this, windowTitle(), error);
            return;
        }
        QDialog::accept();
    }

    void moveSource(int delta)
    {
        const int row = files_->currentRow();
        const int target = row + delta;
        if (row < 0 || target < 0 || target >= files_->count()) return;
        files_->insertItem(target, files_->takeItem(row));
        files_->setCurrentRow(target);
    }

    QComboBox *sourceMode_, *style_, *extension_;
    QListWidget* files_;
    QLineEdit *folder_, *destination_, *title_, *subtitle_;
    QCheckBox* dimensions_;
    QSpinBox *large_, *thumb_, *quality_;
};

} // namespace

void showWebPhotoGallery(PicturaMainWindow& frame)
{
    GalleryDialog dialog(&frame);
    if (dialog.exec() != QDialog::Accepted) return;
    auto job = gallery_start(dialog.config(), dialog.files());
    QProgressDialog progress(tr("Creating gallery…"), tr("Cancel"), 0, 1000, &frame);
    progress.setWindowModality(Qt::WindowModal);
    progress.setMinimumDuration(0);
    progress.setAutoClose(false);
    progress.setAutoReset(false);
    QEventLoop loop;
    QTimer timer;
    timer.setInterval(30);
    QObject::connect(&progress, &QProgressDialog::canceled, &loop, [&] { gallery_cancel(*job); });
    QObject::connect(&timer, &QTimer::timeout, &loop, [&] {
        progress.setValue(static_cast<int>(gallery_progress(*job)));
        if (!gallery_running(*job)) loop.quit();
    });
    timer.start();
    loop.exec();
    progress.hide();
    const QString error = gallery_finish(*job);
    if (!progress.wasCanceled() && !error.isEmpty()) {
        QMessageBox::warning(&frame, tr("Web Photo Gallery"), error);
    }
}

} // namespace pictura
