#include "accessibility.h"
#include <QtGui/QKeyEvent>
#include "picture_package.h"

#include "frame.h"
#include "type_fonts.h"
#include "api/document_bridge.h"

#include <QtCore/QEventLoop>
#include <QtCore/QFileInfo>
#include <QtCore/QMimeData>
#include <QtCore/QSaveFile>
#include <QtCore/QSignalBlocker>
#include <QtCore/QTimer>
#include <QtCore/QUrl>
#include <QtGui/QDragEnterEvent>
#include <QtGui/QDropEvent>
#include <QtGui/QMouseEvent>
#include <QtGui/QPainter>
#include <QtWidgets/QCheckBox>
#include <QtWidgets/QComboBox>
#include <QtWidgets/QDialog>
#include <QtWidgets/QDialogButtonBox>
#include <QtWidgets/QFileDialog>
#include <QtWidgets/QFontComboBox>
#include <QtWidgets/QFormLayout>
#include <QtWidgets/QHeaderView>
#include <QtWidgets/QHBoxLayout>
#include <QtWidgets/QLabel>
#include <QtWidgets/QLineEdit>
#include <QtWidgets/QMessageBox>
#include <QtWidgets/QProgressDialog>
#include <QtWidgets/QPushButton>
#include <QtWidgets/QSpinBox>
#include <QtWidgets/QTableWidget>
#include <QtWidgets/QVBoxLayout>

#include <algorithm>
#include <functional>
#include <memory>
#include <utility>
#include <vector>

namespace pictura {
namespace {

QString text(const char* label) { return QCoreApplication::translate("PicturePackage", label); }

QString qstring(const ::rust::String& value)
{
    return QString::fromUtf8(value.data(), static_cast<qsizetype>(value.size()));
}

const auto photoFilter = QT_TRANSLATE_NOOP("PicturePackage", "Photos (*.jpg *.jpeg *.jpe *.png)");
const auto layoutFilter = QT_TRANSLATE_NOOP("PicturePackage", "Pictura Layout (*.kpl)");

QString millimetres(quint32 value)
{
    return QStringLiteral("%1.%2").arg(value / 1000).arg(value % 1000, 3, 10, QLatin1Char('0'));
}

class Preview : public QWidget {
public:
    explicit Preview(QWidget* parent) : QWidget(parent)
    {
        setMinimumSize(250, 300);
        accessibility::setPaintedRole(this, QAccessible::Graphic);
        setAccessibleName(tr("Photo layout"));
        setObjectName(QStringLiteral("packagePreview"));
    }

    void updateLayout(const PackageLayoutInfo& layout)
    {
        page_ = QSizeF(layout.width, layout.height);
        selected_ = 0;
        regions_.clear();
        for (size_t i = 0; i + 3 < layout.regions.size(); i += 4) {
            regions_.append(QRectF(layout.regions[i], layout.regions[i + 1],
                                   layout.regions[i + 2], layout.regions[i + 3]));
        }
        update();
    }

    void updatePhotos(const QString& base, const QStringList& assigned)
    {
        base_ = base;
        assigned_ = assigned;
        update();
    }

    void allowAssignments(bool allow)
    {
        setAcceptDrops(allow);
        setFocusPolicy(allow ? Qt::StrongFocus : Qt::NoFocus);
    }
    std::function<void(int)> edit;
    std::function<void(int, const QString&)> assign;

protected:
    void paintEvent(QPaintEvent*) override
    {
        QPainter painter(this);
        painter.setRenderHint(QPainter::Antialiasing);
        const QRectF canvas = pageRect();
        painter.fillRect(rect(), palette().alternateBase());
        if (canvas.isEmpty()) return;
        painter.fillRect(canvas, Qt::white);
        const qreal scale = canvas.width() / page_.width();
        for (qsizetype i = 0; i < regions_.size(); ++i) {
            const QRectF region = mapped(regions_[i], canvas, scale);
            painter.fillRect(region, QColor(236, 240, 233));
            painter.setPen(QColor(80, 103, 87));
            painter.drawRect(region);
            if (hasFocus() && selected_ == i)
                painter.drawRect(region.adjusted(3, 3, -3, -3));
            const QString assigned = assigned_.value(i);
            const QString name = QFileInfo(assigned.isEmpty() ? base_ : assigned).fileName();
            const QString label = name.isEmpty() ? QString::number(i + 1) : name;
            painter.save();
            painter.setClipRect(region);
            painter.drawText(region.adjusted(3, 3, -3, -3), Qt::AlignCenter | Qt::TextWordWrap, label);
            painter.restore();
        }
    }

    void keyPressEvent(QKeyEvent* event) override
    {
        if (regions_.isEmpty() || !acceptDrops())
            return QWidget::keyPressEvent(event);
        const int count = int(regions_.size());
        switch (event->key()) {
        case Qt::Key_Left: selected_ = (selected_ + count - 1) % count; break;
        case Qt::Key_Right: selected_ = (selected_ + 1) % count; break;
        case Qt::Key_Space: if (edit) edit(selected_); return;
        default: return QWidget::keyPressEvent(event);
        }
        setAccessibleDescription(tr("Photo %1 of %2").arg(selected_ + 1).arg(count));
        update();
    }

    void mousePressEvent(QMouseEvent* event) override
    {
        const int index = regionAt(event->position());
        if (index >= 0 && edit && event->button() == Qt::LeftButton) edit(index);
    }

    void dragEnterEvent(QDragEnterEvent* event) override
    {
        if (onePhoto(event->mimeData())) event->acceptProposedAction();
    }

    void dropEvent(QDropEvent* event) override
    {
        const int index = regionAt(event->position());
        if (index >= 0 && assign && onePhoto(event->mimeData())) {
            assign(index, event->mimeData()->urls().front().toLocalFile());
            event->acceptProposedAction();
        }
    }

private:
    int selected_ = 0;

    static bool onePhoto(const QMimeData* data)
    {
        const auto urls = data->urls();
        return urls.size() == 1 && urls.front().isLocalFile();
    }

    static QRectF mapped(const QRectF& rect, const QRectF& canvas, qreal scale)
    {
        return {canvas.x() + rect.x() * scale, canvas.y() + rect.y() * scale,
                rect.width() * scale, rect.height() * scale};
    }

    QRectF pageRect() const
    {
        if (page_.isEmpty() || width() < 24 || height() < 24) return {};
        const QSizeF display = page_.scaled(width() - 24, height() - 24, Qt::KeepAspectRatio);
        return {(width() - display.width()) / 2, (height() - display.height()) / 2,
                display.width(), display.height()};
    }

    int regionAt(const QPointF& point) const
    {
        const auto canvas = pageRect();
        if (!canvas.contains(point)) return -1;
        const qreal scale = canvas.width() / page_.width();
        for (qsizetype i = 0; i < regions_.size(); ++i) {
            if (mapped(regions_[i], canvas, scale).contains(point)) return static_cast<int>(i);
        }
        return -1;
    }

    QSizeF page_;
    QList<QRectF> regions_;
    QString base_;
    QStringList assigned_;
};

class LayoutEditor : public QDialog {
public:
    LayoutEditor(const PackageLayoutInfo& layout, QWidget* parent) : QDialog(parent)
    {
        setObjectName(QStringLiteral("packageLayoutEditor"));
        setWindowTitle(text("Edit Picture Package Layout"));
        auto* body = new QVBoxLayout(this);
        auto* form = new QFormLayout;
        body->addLayout(form);
        name_ = new QLineEdit(qstring(layout.name), this);
        name_->setObjectName(QStringLiteral("packageLayoutName"));
        width_ = new QLineEdit(millimetres(layout.width), this);
        height_ = new QLineEdit(millimetres(layout.height), this);
        form->addRow(text("Name"), name_);
        form->addRow(text("Page width (mm)"), width_);
        form->addRow(text("Page height (mm)"), height_);
        auto* content = new QHBoxLayout;
        body->addLayout(content);
        regions_ = new QTableWidget(0, 4, this);
        regions_->setObjectName(QStringLiteral("packageLayoutRegions"));
        regions_->setHorizontalHeaderLabels({text("X"), text("Y"), text("Width"), text("Height")});
        regions_->horizontalHeader()->setSectionResizeMode(QHeaderView::Stretch);
        content->addWidget(regions_, 1);
        preview_ = new Preview(this);
        content->addWidget(preview_);
        preview_->edit = [this](int index) { regions_->setCurrentCell(index, 0); };
        for (size_t offset = 0; offset + 3 < layout.regions.size(); offset += 4) {
            appendRegion({millimetres(layout.regions[offset]), millimetres(layout.regions[offset + 1]),
                          millimetres(layout.regions[offset + 2]), millimetres(layout.regions[offset + 3])});
        }
        auto* row = new QHBoxLayout;
        auto* add = new QPushButton(text("Add Region"), this);
        auto* remove = new QPushButton(text("Remove Region"), this);
        row->addWidget(add);
        row->addWidget(remove);
        row->addStretch();
        body->addLayout(row);
        feedback_ = new QLabel(this);
        feedback_->setWordWrap(true);
        body->addWidget(feedback_);
        auto* actions = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel, this);
        body->addWidget(actions);
        confirm_ = actions->button(QDialogButtonBox::Ok);
        connect(actions, &QDialogButtonBox::accepted, this, &QDialog::accept);
        connect(actions, &QDialogButtonBox::rejected, this, &QDialog::reject);
        for (auto* field : {name_, width_, height_}) {
            connect(field, &QLineEdit::textChanged, this, [this] { updateLayout(); });
        }
        connect(regions_, &QTableWidget::cellChanged, this, [this] { updateLayout(); });
        connect(add, &QPushButton::clicked, this, [this] {
            if (regions_->rowCount() < 64) appendRegion({QStringLiteral("0"), QStringLiteral("0"),
                                                          QStringLiteral("25"), QStringLiteral("25")});
            updateLayout();
        });
        connect(remove, &QPushButton::clicked, this, [this] {
            if (regions_->currentRow() >= 0) regions_->removeRow(regions_->currentRow());
            updateLayout();
        });
        updateLayout();
    }

    PackageLayoutInfo resultLayout() const { return package_check_layout(draft()); }

private:
    void appendRegion(const QStringList& fields)
    {
        const int row = regions_->rowCount();
        regions_->insertRow(row);
        for (int col = 0; col < 4; ++col) regions_->setItem(row, col, new QTableWidgetItem(fields[col]));
    }

    QString draft() const
    {
        QString out = QStringLiteral("pictura-picture-package 1\nname %1\npage-mm %2 %3\n")
            .arg(name_->text(), width_->text(), height_->text());
        for (int row = 0; row < regions_->rowCount(); ++row) {
            QStringList fields;
            for (int col = 0; col < 4; ++col) {
                const auto* item = regions_->item(row, col);
                fields.append(item ? item->text() : QString{});
            }
            out += QStringLiteral("slot-mm ") + fields.join(QLatin1Char(' ')) + QLatin1Char('\n');
        }
        return out;
    }

    void updateLayout()
    {
        auto check = resultLayout();
        const QString error = qstring(check.error);
        feedback_->setText(error);
        confirm_->setEnabled(error.isEmpty());
        if (error.isEmpty()) preview_->updateLayout(check);
    }

    QLineEdit *name_, *width_, *height_;
    QTableWidget* regions_;
    Preview* preview_;
    QLabel* feedback_;
    QPushButton* confirm_;
};

class PackageDialog : public QDialog {
public:
    explicit PackageDialog(QWidget* parent) : QDialog(parent)
    {
        setObjectName(QStringLiteral("picturePackage"));
        setWindowTitle(text("Picture Package"));
        setWindowModality(Qt::WindowModal);
        auto* body = new QVBoxLayout(this);
        auto* columns = new QHBoxLayout;
        body->addLayout(columns);
        auto* form = new QFormLayout;
        columns->addLayout(form, 1);
        preview_ = new Preview(this);
        columns->addWidget(preview_);
        fileMode_ = new QComboBox(this);
        fileMode_->setObjectName(QStringLiteral("packageSourceMode"));
        fileMode_->addItems({text("File"), text("Folder")});
        form->addRow(text("Source"), fileMode_);
        auto* sourceRow = new QHBoxLayout;
        source_ = new QLineEdit(this);
        source_->setObjectName(QStringLiteral("packageSource"));
        auto* browse = new QPushButton(text("Browse…"), this);
        sourceRow->addWidget(source_);
        sourceRow->addWidget(browse);
        form->addRow(text("Photos"), sourceRow);

        preset_ = new QComboBox(this);
        preset_->setObjectName(QStringLiteral("packagePreset"));
        preset_->addItems({text("US Letter · Two 4 × 6 Prints"), text("A4 · Four 3 × 4 Prints"), text("Custom Layout")});
        form->addRow(text("Layout"), preset_);
        auto* tools = new QHBoxLayout;
        auto* edit = new QPushButton(text("Edit Layout…"), this);
        auto* load = new QPushButton(text("Load…"), this);
        auto* save = new QPushButton(text("Save…"), this);
        edit->setObjectName(QStringLiteral("packageEditLayout"));
        load->setObjectName(QStringLiteral("packageLoadLayout"));
        save->setObjectName(QStringLiteral("packageSaveLayout"));
        for (auto* button : {edit, load, save}) tools->addWidget(button);
        form->addRow(tools);
        dimensions_ = new QLabel(this);
        dimensions_->setObjectName(QStringLiteral("packageDimensions"));
        form->addRow(text("Page size"), dimensions_);

        ppi_ = new QSpinBox(this);
        ppi_->setObjectName(QStringLiteral("packageResolution"));
        ppi_->setRange(36, 600);
        ppi_->setValue(300);
        form->addRow(text("Resolution (ppi)"), ppi_);
        mode_ = new QComboBox(this);
        mode_->addItems({text("RGB"), text("Grayscale"), text("CMYK"), text("Lab")});
        form->addRow(text("Color mode"), mode_);
        flatten_ = new QCheckBox(text("Flatten all layers"), this);
        rotate_ = new QCheckBox(text("Rotate photos for best fit"), this);
        flatten_->setObjectName(QStringLiteral("packageFlatten"));
        form->addRow(flatten_);
        form->addRow(rotate_);

        labelMode_ = new QComboBox(this);
        labelMode_->setObjectName(QStringLiteral("packageLabelMode"));
        labelMode_->addItems({text("None"), text("Filename"), text("Custom Text")});
        form->addRow(text("Label"), labelMode_);
        label_ = new QLineEdit(this);
        label_->setObjectName(QStringLiteral("packageLabelText"));
        form->addRow(text("Label text"), label_);
        font_ = new QFontComboBox(this);
        fontSize_ = new QSpinBox(this);
        fontSize_->setRange(6, 72);
        fontSize_->setValue(10);
        form->addRow(text("Label font"), font_);
        form->addRow(text("Label size (pt)"), fontSize_);

        auto* actions = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel, this);
        actions->button(QDialogButtonBox::Ok)->setText(text("Create"));
        body->addWidget(actions);
        connect(actions, &QDialogButtonBox::accepted, this, &PackageDialog::accept);
        connect(actions, &QDialogButtonBox::rejected, this, &QDialog::reject);
        connect(browse, &QPushButton::clicked, this, [this] { chooseSource(); });
        connect(preset_, &QComboBox::currentIndexChanged, this, [this](int index) {
            if (index < 2) setLayout(package_builtin_layout(static_cast<quint8>(index)), index);
            else if (!custom_.text.empty()) setLayout(custom_, 2);
            else setLayout(layout_, 2);
        });
        connect(edit, &QPushButton::clicked, this, [this] {
            LayoutEditor editor(layout_, this);
            if (editor.exec() == QDialog::Accepted) setLayout(editor.resultLayout(), 2);
        });
        connect(load, &QPushButton::clicked, this, [this] { loadLayout(); });
        connect(save, &QPushButton::clicked, this, [this] { saveLayout(); });
        connect(fileMode_, &QComboBox::currentIndexChanged, this, [this](int index) {
            const QString previous = source_->text();
            source_->setText(index == 0 ? file_ : folder_);
            if (index == 0) folder_ = previous;
            else file_ = previous;
            refreshPhotos();
        });
        connect(source_, &QLineEdit::textChanged, this, [this] { refreshPhotos(); });
        connect(labelMode_, &QComboBox::currentIndexChanged, this, [this](int index) { updateLabel(index); });
        preview_->edit = [this](int region) {
            if (fileMode_->currentIndex() != 0) return;
            const QString name = QFileDialog::getOpenFileName(this, text("Replace Photo"), {}, text(photoFilter));
            if (!name.isEmpty()) replace(region, name);
        };
        preview_->assign = [this](int region, const QString& name) { replace(region, name); };
        updateLabel(0);
        setLayout(package_builtin_layout(0), 0);
    }

    PackageConfig config() const
    {
        const auto path = ::rust::String(QFileInfo(source_->text()).absoluteFilePath().toStdString());
        PackageConfig out;
        out.layout = layout_.text;
        if (fileMode_->currentIndex() == 0) out.source = path;
        else out.folder = path;
        out.label_text = ::rust::String(label_->text().toStdString());
        out.font = ::rust::String(font_->currentFont().family().toStdString());
        out.ppi = static_cast<quint32>(ppi_->value());
        out.font_size = static_cast<quint32>(fontSize_->value());
        out.label_mode = static_cast<quint8>(labelMode_->currentIndex());
        out.mode = static_cast<quint8>(mode_->currentIndex());
        out.rotate = rotate_->isChecked();
        out.flatten = flatten_->isChecked();
        return out;
    }

    const QStringList& assigned() const { return assigned_; }
    QString selectedFont() const { return font_->currentFont().family(); }

private:
    void accept() override
    {
        const QFileInfo target(source_->text());
        if (source_->text().isEmpty() || (fileMode_->currentIndex() == 0 && !isPhoto(target))
            || (fileMode_->currentIndex() != 0 && !target.isDir())) {
            QMessageBox::warning(this, windowTitle(), text("Choose a JPEG or PNG photo, or a folder of photos."));
            return;
        }
        if (label_->text().toUcs4().size() > 256) {
            QMessageBox::warning(this, windowTitle(), text("A label can contain at most 256 characters."));
            return;
        }
        QDialog::accept();
    }

    static bool isPhoto(const QFileInfo& info)
    {
        const QString suffix = info.suffix().toLower();
        return info.isFile() && !info.isSymLink() && (suffix == QStringLiteral("png")
            || suffix == QStringLiteral("jpg") || suffix == QStringLiteral("jpeg") || suffix == QStringLiteral("jpe"));
    }

    void chooseSource()
    {
        const QString path = fileMode_->currentIndex() == 0
            ? QFileDialog::getOpenFileName(this, text("Select Photo"), source_->text(), text(photoFilter))
            : QFileDialog::getExistingDirectory(this, text("Photo Folder"), source_->text());
        if (!path.isEmpty()) source_->setText(path);
    }

    void setLayout(const PackageLayoutInfo& layout, int index)
    {
        if (!layout.error.empty()) {
            QMessageBox::warning(this, windowTitle(), qstring(layout.error));
            return;
        }
        const bool changed = qstring(layout_.text) != qstring(layout.text);
        layout_ = layout;
        if (index == 2) custom_ = layout;
        QSignalBlocker blocker(preset_);
        preset_->setCurrentIndex(index);
        dimensions_->setText(QStringLiteral("%1 × %2 mm").arg(millimetres(layout.width), millimetres(layout.height)));
        preview_->updateLayout(layout);
        if (changed) {
            assigned_.clear();
            assigned_.resize(static_cast<qsizetype>(layout.regions.size() / 4));
        }
        refreshPhotos();
    }

    void loadLayout()
    {
        const QString path = QFileDialog::getOpenFileName(this, text("Load Layout"), {}, text(layoutFilter));
        if (!path.isEmpty()) setLayout(package_load_layout(path), 2);
    }

    void saveLayout()
    {
        QString path = QFileDialog::getSaveFileName(this, text("Save Layout"), {}, text(layoutFilter));
        if (path.isEmpty()) return;
        if (QFileInfo(path).suffix().isEmpty()) {
            path += QStringLiteral(".kpl");
            if (QFileInfo::exists(path) && QMessageBox::question(this, windowTitle(),
                    text("Replace the existing layout?")) != QMessageBox::Yes) return;
        }
        const QByteArray data = qstring(layout_.text).toUtf8();
        QSaveFile file(path);
        if (!file.open(QIODevice::WriteOnly) || file.write(data) != data.size() || !file.commit()) {
            QMessageBox::warning(this, windowTitle(), file.errorString());
        }
    }

    void replace(int region, const QString& path)
    {
        if (fileMode_->currentIndex() != 0 || region < 0 || region >= assigned_.size()) return;
        const QFileInfo photo(path);
        if (!isPhoto(photo)) {
            QMessageBox::warning(this, windowTitle(), text("Choose a regular JPEG or PNG photo."));
            return;
        }
        assigned_[region] = photo.absoluteFilePath();
        refreshPhotos();
    }

    void refreshPhotos()
    {
        const bool file = fileMode_->currentIndex() == 0;
        preview_->allowAssignments(file);
        preview_->updatePhotos(file ? source_->text() : QString{}, file ? assigned_ : QStringList{});
    }

    void updateLabel(int index)
    {
        label_->setEnabled(index == 2);
        font_->setEnabled(index != 0);
        fontSize_->setEnabled(index != 0);
    }

    PackageLayoutInfo layout_{}, custom_{};
    QStringList assigned_;
    QString file_, folder_;
    Preview* preview_;
    QComboBox *fileMode_, *preset_, *mode_, *labelMode_;
    QLineEdit *source_, *label_;
    QLabel* dimensions_;
    QSpinBox *ppi_, *fontSize_;
    QCheckBox *flatten_, *rotate_;
    QFontComboBox* font_;
};

} // namespace

bool publishPicturePackage(PicturaMainWindow& frame, PackageJob& job,
                           const std::function<bool(quint32, PictureView&)>& install)
{
    if (package_cancelled(job)) return false;
    const quint32 count = package_page_count(job);
    if (count == 0) return false;
    std::vector<std::unique_ptr<PictureView>> views;
    views.reserve(count);
    for (quint32 index = 0; index < count; ++index) {
        auto view = std::make_unique<PictureView>();
        if (package_cancelled(job) || !install(index, *view)) return false;
        views.push_back(std::move(view));
    }
    if (package_cancelled(job)) return false;
    for (auto& view : views) frame.addDocument(view.release(), {});
    return true;
}

void showPicturePackage(PicturaMainWindow& frame)
{
    PackageDialog dialog(&frame);
    if (dialog.exec() != QDialog::Accepted) return;
    PictureView colorContext;
    frame.applyColorSettings(&colorContext);
    const auto config = dialog.config();
    if (config.label_mode != 0) registerTypeFont(dialog.selectedFont());
    auto job = package_start(colorContext, config, dialog.assigned());
    QProgressDialog progress(text("Creating picture packages…"), text("Cancel"), 0, 1000, &frame);
    progress.setWindowModality(Qt::WindowModal);
    progress.setMinimumDuration(0);
    progress.setAutoClose(false);
    progress.setAutoReset(false);
    QEventLoop loop;
    QTimer timer;
    timer.setInterval(30);
    QObject::connect(&progress, &QProgressDialog::canceled, &loop, [&] { package_cancel(*job); });
    QObject::connect(&timer, &QTimer::timeout, &loop, [&] {
        progress.setValue(static_cast<int>(package_progress(*job)));
        if (!package_running(*job)) loop.quit();
    });
    timer.start();
    loop.exec();
    progress.hide();
    const QString error = package_finish(*job);
    if (!error.isEmpty()) {
        if (!progress.wasCanceled()) QMessageBox::warning(&frame, text("Picture Package"), error);
        return;
    }
    const bool published = !progress.wasCanceled() && publishPicturePackage(frame, *job,
        [&](quint32 index, PictureView& view) { return package_install(*job, index, view); });
    if (!published && !progress.wasCanceled() && !package_cancelled(*job)) {
        QMessageBox::warning(&frame, text("Picture Package"), text("Could not prepare the package documents."));
    }
}

} // namespace pictura
