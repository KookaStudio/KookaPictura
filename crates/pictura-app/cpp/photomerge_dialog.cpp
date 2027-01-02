#include "photomerge_dialog.h"

#include "dialogs.h"
#include "frame.h"
#include "api/filters_bridge.h"

#include <QtCore/QCoreApplication>
#include <QtCore/QEvent>
#include <QtCore/QEventLoop>
#include <QtCore/QFileInfo>
#include <QtCore/QPointer>
#include <QtCore/QTimer>
#include <QtCore/QtAlgorithms>
#include <QtWidgets/QCheckBox>
#include <QtWidgets/QComboBox>
#include <QtWidgets/QDialog>
#include <QtWidgets/QDialogButtonBox>
#include <QtWidgets/QFileDialog>
#include <QtWidgets/QFormLayout>
#include <QtWidgets/QLabel>
#include <QtWidgets/QLineEdit>
#include <QtWidgets/QListWidget>
#include <QtWidgets/QMessageBox>
#include <QtWidgets/QProgressDialog>
#include <QtWidgets/QPushButton>
#include <QtWidgets/QStatusBar>

#include <memory>

namespace pictura {
namespace {

QString trMerge(const char* label)
{
    return QCoreApplication::translate("PhotomergeDialog", label);
}

void showMessage(QWidget* owner, QMessageBox::Icon icon, const QString& message)
{
    QMessageBox box(icon, trMerge("Photomerge"), message, QMessageBox::Ok, owner);
    box.setTextFormat(Qt::PlainText);
    runDialog(box, owner);
}

bool supportedPhoto(const QString& path)
{
    const QString suffix = QFileInfo(path).suffix().toLower();
    return suffix == QStringLiteral("png") || suffix == QStringLiteral("jpg")
        || suffix == QStringLiteral("jpeg") || suffix == QStringLiteral("jpe");
}

class PhotomergeDialog final : public QDialog {
public:
    PhotomergeDialog(PicturaMainWindow& window, const QStringList& selected)
        : QDialog(&window)
    {
        setObjectName(QStringLiteral("photomergeDialog"));
        setWindowTitle(trMerge("Photomerge"));
        auto* body = new QVBoxLayout(this);
        auto* form = new QFormLayout;
        body->addLayout(form);

        source_ = new QComboBox(this);
        source_->setObjectName(QStringLiteral("photomergeSource"));
        source_->addItems({trMerge("Files"), trMerge("Folder")});
        form->addRow(trMerge("Use"), source_);
        layout_ = new QComboBox(this);
        layout_->setObjectName(QStringLiteral("photomergeLayout"));
        layout_->addItems({trMerge("Auto"), trMerge("Perspective"), trMerge("Cylindrical"),
                           trMerge("Spherical"), trMerge("Collage"), trMerge("Reposition")});
        form->addRow(trMerge("Layout"), layout_);

        files_ = new QListWidget(this);
        files_->setObjectName(QStringLiteral("photomergeFiles"));
        files_->setSelectionMode(QAbstractItemView::ExtendedSelection);
        body->addWidget(files_);
        folder_ = new QLineEdit(this);
        folder_->setObjectName(QStringLiteral("photomergeFolder"));
        folder_->setReadOnly(true);
        body->addWidget(folder_);

        sourceNotice_ = new QLabel(this);
        sourceNotice_->setWordWrap(true);
        sourceNotice_->hide();
        body->addWidget(sourceNotice_);
        auto* sourceButtons = new QHBoxLayout;
        auto* browse = new QPushButton(trMerge("Browse…"), this);
        browse->setObjectName(QStringLiteral("photomergeBrowse"));
        auto* remove = new QPushButton(trMerge("Remove"), this);
        remove->setObjectName(QStringLiteral("photomergeRemove"));
        auto* addOpen = new QPushButton(trMerge("Add Saved Open Files"), this);
        addOpen->setObjectName(QStringLiteral("photomergeAddOpen"));
        addOpen->setToolTip(trMerge("Uses the saved copy on disk."));
        sourceButtons->addWidget(browse);
        sourceButtons->addWidget(remove);
        sourceButtons->addWidget(addOpen);
        sourceButtons->addStretch();
        body->addLayout(sourceButtons);

        auto makeToggle = [&](const char* label, const char* name, bool enabled) {
            auto* box = new QCheckBox(trMerge(label), this);
            box->setObjectName(QString::fromLatin1(name));
            box->setChecked(enabled);
            body->addWidget(box);
            return box;
        };
        blend_ = makeToggle("Blend Images Together", "photomergeBlend", true);
        vignette_ = makeToggle("Vignette Removal", "photomergeVignette", false);
        geometric_ = makeToggle("Geometric Distortion Correction", "photomergeGeometric", false);

        auto* buttons = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel, this);
        buttons->button(QDialogButtonBox::Ok)->setObjectName(QStringLiteral("photomergeOk"));
        body->addWidget(buttons);
        connect(buttons, &QDialogButtonBox::accepted, this, &QDialog::accept);
        connect(buttons, &QDialogButtonBox::rejected, this, &QDialog::reject);

        for (int i = 0; i < window.documentCount(); ++i) {
            const QString path = window.documentPath(i);
            if (supportedPhoto(path) && QFileInfo(path).isFile()) {
                saved_.append(path);
            }
        }
        const auto update = [=] {
            const bool folderMode = source_->currentIndex() == 1;
            folder_->setVisible(folderMode);
            files_->setVisible(!folderMode);
            remove->setEnabled(!folderMode && !files_->selectedItems().isEmpty());
            addOpen->setEnabled(!folderMode && !saved_.isEmpty());
            const bool ready = folderMode ? !folder_->text().isEmpty()
                                          : files_->count() >= 2 && files_->count() <= 12;
            buttons->button(QDialogButtonBox::Ok)->setEnabled(ready);
        };
        connect(source_, &QComboBox::currentIndexChanged, this, update);
        connect(files_, &QListWidget::itemSelectionChanged, this, update);
        connect(remove, &QPushButton::clicked, this, [=] {
            qDeleteAll(files_->selectedItems());
            sourceNotice_->hide();
            update();
        });
        connect(addOpen, &QPushButton::clicked, this, [=] {
            addFiles(saved_);
            update();
        });
        connect(browse, &QPushButton::clicked, this, [=] {
            const QString start = rememberedFileDialogDirectory();
            if (source_->currentIndex() == 1) {
                const QString folder = QFileDialog::getExistingDirectory(this, trMerge("Choose photos folder"), start);
                if (!folder.isEmpty()) folder_->setText(folder);
            } else {
                const QStringList paths = QFileDialog::getOpenFileNames(this, trMerge("Choose overlapping photos"), start,
                    trMerge("JPEG and PNG (*.jpg *.jpeg *.jpe *.png *.JPG *.JPEG *.JPE *.PNG)"));
                addFiles(paths);
            }
            update();
        });
        addFiles(selected);
        update();
    }

    PhotomergeOptions options() const
    {
        PhotomergeOptions result;
        if (source_->currentIndex() == 1) {
            result.folder = folder_->text();
        } else {
            for (int i = 0; i < files_->count(); ++i) {
                result.files.append(files_->item(i)->data(Qt::UserRole).toString());
            }
        }
        result.layout = layout_->currentIndex();
        result.blend = blend_->isChecked();
        result.vignette = vignette_->isChecked();
        result.geometric = geometric_->isChecked();
        return result;
    }

private:
    void addFiles(const QStringList& paths)
    {
        auto rejectSelection = [&] {
            sourceNotice_->setText(trMerge("Choose at most 12 photos. The source list has not changed."));
            sourceNotice_->show();
        };
        if (paths.size() > 12) {
            rejectSelection();
            return;
        }
        QList<QPair<QString, QString>> added;
        for (const QString& path : paths) {
            const QFileInfo info(path);
            const QString canonical = info.canonicalFilePath();
            if (canonical.isEmpty() || !supportedPhoto(path)) continue;
            bool exists = false;
            for (int i = 0; i < files_->count(); ++i) {
                exists |= files_->item(i)->data(Qt::UserRole + 1).toString() == canonical;
            }
            for (const auto& entry : added) {
                exists |= entry.second == canonical;
            }
            if (!exists) added.append(qMakePair(path, canonical));
        }
        if (files_->count() + added.size() > 12) {
            rejectSelection();
            return;
        }
        sourceNotice_->hide();
        for (const auto& entry : added) {
            auto* item = new QListWidgetItem(QFileInfo(entry.first).fileName(), files_);
            item->setData(Qt::UserRole, entry.first);
            item->setData(Qt::UserRole + 1, entry.second);
            item->setToolTip(entry.first);
        }
    }

    QStringList saved_;
    QComboBox* source_ = nullptr;
    QComboBox* layout_ = nullptr;
    QListWidget* files_ = nullptr;
    QLineEdit* folder_ = nullptr;
    QLabel* sourceNotice_ = nullptr;
    QCheckBox* blend_ = nullptr;
    QCheckBox* vignette_ = nullptr;
    QCheckBox* geometric_ = nullptr;
};

class CancelOnClose final : public QObject {
public:
    explicit CancelOnClose(const PhotomergeJob& job)
        : job_(job)
    {
    }

protected:
    bool eventFilter(QObject*, QEvent* event) override
    {
        if (event->type() == QEvent::Close) photomerge_cancel(job_);
        return false;
    }

private:
    const PhotomergeJob& job_;
};

} // namespace

bool runPhotomerge(PicturaMainWindow& frame, const PhotomergeOptions& options, QString* message,
                   const std::function<bool(bool completed)>& allowStage)
{
    if (message) message->clear();
    auto job = photomerge_start(options.files, options.folder, options.layout, options.blend,
                                options.vignette, options.geometric);
    QPointer<PicturaMainWindow> owner(&frame);
    QPointer<QProgressDialog> progress = new QProgressDialog(trMerge("Stitching photos…"), trMerge("Cancel"), 0, 1000, &frame);
    progress->setObjectName(QStringLiteral("photomergeProgress"));
    progress->setWindowModality(Qt::WindowModal);
    progress->setMinimumDuration(0);
    progress->setAutoClose(false);
    progress->setAutoReset(false);
    CancelOnClose closeMonitor(*job);
    frame.installEventFilter(&closeMonitor);

    QEventLoop loop;
    QTimer tick;
    tick.setInterval(25);
    bool terminal = false;
    QObject::connect(&frame, &QObject::destroyed, &loop, [&] {
        photomerge_cancel(*job);
        terminal = true;
        loop.quit();
    });
    QObject::connect(progress.data(), &QProgressDialog::canceled, &loop, [&] { photomerge_cancel(*job); });
    QObject::connect(&tick, &QTimer::timeout, &loop, [&] {
        tick.stop();
        if (progress) progress->setValue(photomerge_progress(*job));
        if (terminal || !photomerge_running(*job)) {
            terminal = true;
            loop.quit();
        } else {
            tick.start();
        }
    });

    progress->show();
    if (allowStage && !allowStage(false)) photomerge_cancel(*job);
    if (!terminal) {
        tick.start();
        loop.exec();
    }
    tick.stop();
    delete progress.data();

    if (!owner || (allowStage && !allowStage(true))) photomerge_cancel(*job);
    if (!owner || !photomerge_finish(*job)) {
        if (message) *message = owner ? photomerge_message(*job) : trMerge("Photomerge cancelled.");
        return false;
    }
    auto view = std::make_unique<PictureView>();
    if (!photomerge_install(*job, *view)) {
        if (message) *message = photomerge_message(*job);
        return false;
    }
    owner->addDocument(view.release(), {});
    if (message) *message = photomerge_message(*job);
    return true;
}

void showPhotomergeDialog(PicturaMainWindow& frame, const QStringList& selected)
{
    QPointer<PicturaMainWindow> owner(&frame);
    QPointer<PhotomergeDialog> dialog = new PhotomergeDialog(frame, selected);
    const int response = runDialog(*dialog, &frame);
    if (!dialog || !owner) return;
    if (response != QDialog::Accepted) {
        delete dialog.data();
        return;
    }
    const auto options = dialog->options();
    delete dialog.data();
    QString message;
    if (runPhotomerge(*owner, options, &message)) {
        if (owner && !message.isEmpty()) showMessage(owner, QMessageBox::Information, message);
    } else if (owner && !message.isEmpty()) {
        if (message == QLatin1String("Photomerge cancelled.")) {
            owner->statusBar()->showMessage(trMerge("Photomerge cancelled."), 5000);
        } else {
            showMessage(owner, QMessageBox::Warning, message);
        }
    }
}

} // namespace pictura
