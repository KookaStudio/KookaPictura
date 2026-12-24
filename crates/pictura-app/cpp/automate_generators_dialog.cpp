#include "automate_generators_dialog.h"
#include "api/engine_bridge.h"
#include "dialogs.h"

#include <QtCore/QAbstractItemModel>
#include <QtCore/QDir>
#include <QtCore/QDirIterator>
#include <QtCore/QFileInfo>
#include <QtCore/QSignalBlocker>
#include <QtCore/QVariant>
#include <QtGui/QFontMetricsF>
#include <QtWidgets/QCheckBox>
#include <QtWidgets/QComboBox>
#include <QtWidgets/QDialogButtonBox>
#include <QtWidgets/QDoubleSpinBox>
#include <QtWidgets/QFileDialog>
#include <QtWidgets/QFontComboBox>
#include <QtWidgets/QFormLayout>
#include <QtWidgets/QGroupBox>
#include <QtWidgets/QHBoxLayout>
#include <QtWidgets/QLineEdit>
#include <QtWidgets/QListWidget>
#include <QtWidgets/QMessageBox>
#include <QtWidgets/QPushButton>
#include <QtWidgets/QRadioButton>
#include <QtWidgets/QSpinBox>
#include <QtWidgets/QVBoxLayout>
#include <algorithm>
#include <cmath>
#include <limits>

namespace pictura {
namespace {

const QStringList& generatorSourceSuffixes()
{
    static const QStringList suffixes{QStringLiteral("png"), QStringLiteral("jpg"),
                                      QStringLiteral("jpeg"), QStringLiteral("jpe")};
    return suffixes;
}

} // namespace

PdfPresentationDialog::PdfPresentationDialog(const QList<PresentationSource>& openDocuments,
                                             const QString& startFolder, QWidget* parent)
    : QDialog(parent), openDocuments_(openDocuments), startFolder_(startFolder)
{
    setObjectName(QStringLiteral("pdfPresentationDialog"));
    setWindowTitle(tr("PDF Presentation"));
    setWindowModality(Qt::WindowModal);
    auto* layout = new QVBoxLayout(this);
    auto* content = new QHBoxLayout;
    layout->addLayout(content, 1);

    auto* sourceGroup = new QGroupBox(tr("Source Files"), this);
    sourceGroup->setObjectName(QStringLiteral("presentationSourceGroup"));
    auto* sourceLayout = new QVBoxLayout(sourceGroup);
    auto* open = new QCheckBox(tr("Add Open Files"), sourceGroup);
    open->setObjectName(QStringLiteral("presentationAddOpen"));
    open->setEnabled(!openDocuments_.isEmpty());
    sourceLayout->addWidget(open);

    auto* sourceRow = new QHBoxLayout;
    files_ = new QListWidget(sourceGroup);
    files_->setObjectName(QStringLiteral("presentationSources"));
    files_->setAccessibleName(tr("Source Files"));
    files_->setSelectionMode(QAbstractItemView::ExtendedSelection);
    files_->setDragDropMode(QAbstractItemView::InternalMove);
    files_->setDefaultDropAction(Qt::MoveAction);
    files_->setDropIndicatorShown(true);
    sourceRow->addWidget(files_, 1);
    auto* buttons = new QVBoxLayout;
    auto makeButton = [sourceGroup](QBoxLayout* placement, const QString& label, const char* name) {
        auto* button = new QPushButton(label, sourceGroup);
        button->setObjectName(QString::fromLatin1(name));
        placement->addWidget(button);
        return button;
    };
    auto* browse = makeButton(buttons, tr("Browse…"), "presentationBrowse");
    auto* duplicate = makeButton(buttons, tr("Duplicate"), "presentationDuplicate");
    auto* remove = makeButton(buttons, tr("Remove"), "presentationRemove");
    auto* sort = makeButton(buttons, tr("Sort by Name"), "presentationSort");
    buttons->addStretch();
    sourceRow->addLayout(buttons);
    sourceLayout->addLayout(sourceRow, 1);

    auto* reorder = new QHBoxLayout;
    auto* up = makeButton(reorder, tr("Move Up"), "presentationUp");
    auto* down = makeButton(reorder, tr("Move Down"), "presentationDown");
    reorder->addStretch();
    sourceLayout->addLayout(reorder);
    content->addWidget(sourceGroup, 1);

    auto* optionsColumn = new QVBoxLayout;
    content->addLayout(optionsColumn);
    auto* outputGroup = new QGroupBox(tr("Output Options"), this);
    outputGroup->setObjectName(QStringLiteral("presentationOutputGroup"));
    auto* outputLayout = new QVBoxLayout(outputGroup);
    auto* documentMode = new QRadioButton(tr("Multi-Page Document"), outputGroup);
    documentMode->setObjectName(QStringLiteral("presentationDocumentMode"));
    documentMode->setChecked(true);
    presentationMode_ = new QRadioButton(tr("Presentation"), outputGroup);
    presentationMode_->setObjectName(QStringLiteral("presentationSlideshowMode"));
    outputLayout->addWidget(documentMode);
    outputLayout->addWidget(presentationMode_);
    optionsColumn->addWidget(outputGroup);

    auto* presentation = new QGroupBox(tr("Presentation Options"), this);
    presentation->setObjectName(QStringLiteral("presentationPlaybackGroup"));
    auto* presentationForm = new QFormLayout(presentation);
    timedAdvance_ = new QCheckBox(tr("Advance Every"), presentation);
    timedAdvance_->setObjectName(QStringLiteral("presentationTimedAdvance"));
    advanceSeconds_ = new QSpinBox(presentation);
    advanceSeconds_->setObjectName(QStringLiteral("presentationAdvanceSeconds"));
    advanceSeconds_->setAccessibleName(tr("Advance interval"));
    advanceSeconds_->setRange(1, 300);
    advanceSeconds_->setValue(5);
    advanceSeconds_->setSuffix(tr(" seconds"));
    presentationForm->addRow(timedAdvance_, advanceSeconds_);
    transition_ = new QComboBox(presentation);
    transition_->setObjectName(QStringLiteral("presentationTransition"));
    transition_->addItems({tr("None"), tr("Dissolve"), tr("Wipe Left to Right"),
                           tr("Vertical Blinds"), tr("Box In")});
    presentationForm->addRow(tr("Transition"), transition_);
    optionsColumn->addWidget(presentation);
    optionsColumn->addStretch();

    presentation->setEnabled(false);
    advanceSeconds_->setEnabled(false);
    connect(presentationMode_, &QRadioButton::toggled, presentation, &QWidget::setEnabled);
    connect(timedAdvance_, &QCheckBox::toggled, advanceSeconds_, &QWidget::setEnabled);

    auto* actions = new QDialogButtonBox(QDialogButtonBox::Save | QDialogButtonBox::Cancel, this);
    layout->addWidget(actions);
    auto* save = actions->button(QDialogButtonBox::Save);
    save->setDefault(true);
    const auto updateActions = [this, duplicate, remove, sort, up, down, save] {
        const auto selected = files_->selectedItems();
        const int row = selected.size() == 1 ? files_->row(selected.first()) : -1;
        const int count = files_->count();
        duplicate->setEnabled(!selected.isEmpty());
        remove->setEnabled(!selected.isEmpty());
        sort->setEnabled(count > 1);
        up->setEnabled(row > 0);
        down->setEnabled(row >= 0 && row + 1 < count);
        save->setEnabled(count > 0);
    };
    connect(files_, &QListWidget::itemSelectionChanged, this, updateActions);
    connect(files_->model(), &QAbstractItemModel::rowsInserted, this, updateActions);
    connect(files_->model(), &QAbstractItemModel::rowsRemoved, this, updateActions);
    connect(files_->model(), &QAbstractItemModel::rowsMoved, this, updateActions);
    connect(files_->model(), &QAbstractItemModel::layoutChanged, this, updateActions);
    updateActions();

    connect(browse, &QPushButton::clicked, this, [this] {
        QStringList patterns;
        for (const QString& suffix : generatorSourceSuffixes()) {
            patterns.append(QStringLiteral("*.") + suffix);
        }
        const auto paths = getOpenFileNames(this, tr("Choose Source Files"), startFolder_,
            {tr("PNG and JPEG Images (%1)").arg(patterns.join(QLatin1Char(' ')))});
        if (!paths.isEmpty()) startFolder_ = QFileInfo(paths.first()).absolutePath();
        addFiles(paths);
    });
    const auto isOpenSource = [this](const QListWidgetItem* item) {
        return entries_.at(item->data(Qt::UserRole).toInt()).path.isEmpty();
    };
    connect(open, &QCheckBox::toggled, this, [this, isOpenSource](bool checked) {
        if (checked) {
            for (const auto& source : openDocuments_) {
                appendSource(source);
            }
        } else {
            for (int row = files_->count() - 1; row >= 0; --row) {
                if (isOpenSource(files_->item(row))) {
                    delete files_->takeItem(row);
                }
            }
        }
    });
    connect(duplicate, &QPushButton::clicked, this, [this] {
        for (int row = files_->count() - 1; row >= 0; --row) {
            const auto* item = files_->item(row);
            if (item->isSelected()) {
                files_->insertItem(row + 1, item->clone());
            }
        }
    });
    connect(remove, &QPushButton::clicked, this, [this, open, isOpenSource] {
        qDeleteAll(files_->selectedItems());
        for (int row = 0; row < files_->count(); ++row) {
            if (isOpenSource(files_->item(row))) return;
        }
        const QSignalBlocker block(open);
        open->setChecked(false);
    });
    connect(sort, &QPushButton::clicked, this, [this] { files_->sortItems(); });
    connect(up, &QPushButton::clicked, this, [this] { moveSelected(-1); });
    connect(down, &QPushButton::clicked, this, [this] { moveSelected(1); });
    connect(actions, &QDialogButtonBox::rejected, this, &QDialog::reject);
    connect(actions, &QDialogButtonBox::accepted, this, [this] {
        if (files_->count() == 0 || files_->count() > 500) {
            QMessageBox::warning(this, tr("PDF Presentation"), tr("Choose between 1 and 500 pages."));
            return;
        }
        accept();
    });
}

PdfPresentationConfig PdfPresentationDialog::presentationOptions() const
{
    if (!presentationMode_->isChecked()) return {};
    return {true, timedAdvance_->isChecked() ? advanceSeconds_->value() : 0,
            transition_->currentIndex()};
}

void PdfPresentationDialog::appendSource(const PresentationSource& source)
{
    auto* item = new QListWidgetItem(source.label);
    item->setFlags(item->flags() & ~Qt::ItemIsDropEnabled);
    item->setData(Qt::UserRole, static_cast<int>(entries_.size()));
    entries_.append(source);
    item->setToolTip(source.path);
    files_->addItem(item);
}

void PdfPresentationDialog::addFiles(const QStringList& paths)
{
    for (const auto& path : paths)
        if (QFileInfo(path).isFile()) appendSource({QFileInfo(path).fileName(), path, nullptr});
}

QList<PresentationSource> PdfPresentationDialog::sources() const
{
    QList<PresentationSource> result;
    for (int i = 0; i < files_->count(); ++i) {
        const auto* item = files_->item(i);
        result.append(entries_.at(item->data(Qt::UserRole).toInt()));
    }
    return result;
}

void PdfPresentationDialog::moveSelected(int delta)
{
    const auto selected = files_->selectedItems();
    if (selected.size() != 1) return;
    const int row = files_->row(selected.first());
    const int target = row + delta;
    if (row < 0 || target < 0 || target >= files_->count()) return;
    files_->model()->moveRow({}, row, {}, target + (delta > 0 ? 1 : 0));
}

QStringList contactSheetFiles(const QString& folder, QString* error)
{
    if (error) error->clear();
    const QFileInfo info(folder);
    if (folder.trimmed().isEmpty() || !info.isDir() || !info.isReadable()) {
        if (error) *error = QObject::tr("Cannot read the source folder.");
        return {};
    }
    const QDir dir(folder);
    QStringList names;
    QDirIterator entries(folder, QDir::AllEntries | QDir::Hidden | QDir::System | QDir::NoDotAndDotDot);
    int scanned = 0;
    while (entries.hasNext()) {
        entries.next();
        if (++scanned > 10000) {
            if (error) *error = QObject::tr("The folder has more than 10,000 entries.");
            return {};
        }
        const QFileInfo entry = entries.fileInfo();
        if (entry.isHidden() || !entry.isFile()
            || !generatorSourceSuffixes().contains(entry.suffix(), Qt::CaseInsensitive)) {
            continue;
        }
        if (names.size() == 100) {
            if (error) *error = QObject::tr("Contact sheets accept at most 100 images.");
            return {};
        }
        names.append(entry.fileName());
    }
    std::sort(names.begin(), names.end(), [](const QString& a, const QString& b) {
        const int folded = QString::compare(a, b, Qt::CaseInsensitive);
        return folded == 0 ? a < b : folded < 0;
    });
    if (names.isEmpty() && error) *error = QObject::tr("The folder contains no supported images.");
    for (QString& name : names) name = dir.absoluteFilePath(name);
    return names;
}

ContactSheetDialog::ContactSheetDialog(const QString& startFolder, QWidget* parent) : QDialog(parent)
{
    setObjectName(QStringLiteral("contactSheetDialog"));
    setWindowTitle(tr("Contact Sheet II"));
    setWindowModality(Qt::WindowModal);
    auto* layout = new QVBoxLayout(this);
    auto* form = new QFormLayout;
    auto* folderRow = new QHBoxLayout;
    folder_ = new QLineEdit(startFolder, this);
    folder_->setObjectName(QStringLiteral("contactSheetFolder"));
    auto* browse = new QPushButton(tr("Browse…"), this);
    folderRow->addWidget(folder_); folderRow->addWidget(browse);
    form->addRow(tr("Folder:"), folderRow);
    connect(browse, &QPushButton::clicked, this, [this] {
        const auto path = QFileDialog::getExistingDirectory(this, tr("Choose a Folder"), folder_->text());
        if (!path.isEmpty()) folder_->setText(path);
    });
    auto number = [this](const char* name, double value, double maximum) {
        auto* box = new QDoubleSpinBox(this); box->setObjectName(QLatin1String(name));
        box->setDecimals(2); box->setRange(0, maximum); box->setValue(value); return box;
    };
    width_ = number("sheetWidth", 8, 100000); height_ = number("sheetHeight", 10, 100000);
    resolution_ = number("sheetResolution", 72, 65535);
    form->addRow(tr("Width (inches):"), width_); form->addRow(tr("Height (inches):"), height_);
    form->addRow(tr("Resolution (ppi):"), resolution_);
    mode_ = new QComboBox(this); mode_->setObjectName(QStringLiteral("sheetMode"));
    mode_->addItems({tr("RGB"), tr("Grayscale"), tr("CMYK"), tr("Lab")}); form->addRow(tr("Mode:"), mode_);
    columns_ = new QSpinBox(this); columns_->setObjectName(QStringLiteral("sheetColumns")); columns_->setRange(1, 10000); columns_->setValue(5);
    rows_ = new QSpinBox(this); rows_->setObjectName(QStringLiteral("sheetRows")); rows_->setRange(1, 10000); rows_->setValue(6);
    form->addRow(tr("Columns:"), columns_); form->addRow(tr("Rows:"), rows_);
    order_ = new QComboBox(this); order_->setObjectName(QStringLiteral("sheetOrder")); order_->addItems({tr("Across First"), tr("Down First")}); form->addRow(tr("Place:"), order_);
    autoSpacing_ = new QCheckBox(tr("Use Auto Spacing"), this); autoSpacing_->setObjectName(QStringLiteral("sheetAutoSpacing")); autoSpacing_->setChecked(true); form->addRow(autoSpacing_);
    horizontalGap_ = number("sheetHorizontalGap", 0, 100000); verticalGap_ = number("sheetVerticalGap", 0, 100000);
    form->addRow(tr("Horizontal spacing (pixels):"), horizontalGap_); form->addRow(tr("Vertical spacing (pixels):"), verticalGap_);
    horizontalGap_->setEnabled(false); verticalGap_->setEnabled(false);
    connect(autoSpacing_, &QCheckBox::toggled, horizontalGap_, &QWidget::setDisabled);
    connect(autoSpacing_, &QCheckBox::toggled, verticalGap_, &QWidget::setDisabled);
    rotate_ = new QCheckBox(tr("Rotate For Best Fit"), this); rotate_->setObjectName(QStringLiteral("sheetRotate")); form->addRow(rotate_);
    captions_ = new QCheckBox(tr("Use Filename as Caption"), this); captions_->setObjectName(QStringLiteral("sheetCaptions")); form->addRow(captions_);
    font_ = new QFontComboBox(this); font_->setObjectName(QStringLiteral("sheetFont")); form->addRow(tr("Font:"), font_);
    fontSize_ = number("sheetFontSize", 12, 10000); form->addRow(tr("Font size (points):"), fontSize_);
    flatten_ = new QCheckBox(tr("Flatten All Layers"), this); flatten_->setObjectName(QStringLiteral("sheetFlatten")); flatten_->setChecked(true); form->addRow(flatten_);
    layout->addLayout(form);
    auto* actions = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel, this); layout->addWidget(actions);
    connect(actions, &QDialogButtonBox::rejected, this, &QDialog::reject);
    connect(actions, &QDialogButtonBox::accepted, this, [this] {
        const QString error = validate(options());
        if (!error.isEmpty()) { QMessageBox::warning(this, tr("Contact Sheet II"), error); return; }
        accept();
    });
}

ContactSheetOptions ContactSheetDialog::options() const
{
    ContactSheetOptions o;
    o.folder = folder_->text(); o.width = width_->value(); o.height = height_->value(); o.resolution = resolution_->value();
    o.mode = mode_->currentIndex(); o.columns = columns_->value(); o.rows = rows_->value(); o.downFirst = order_->currentIndex() == 1;
    o.autoSpacing = autoSpacing_->isChecked(); o.horizontalGap = horizontalGap_->value(); o.verticalGap = verticalGap_->value();
    o.rotate = rotate_->isChecked(); o.captions = captions_->isChecked(); o.font = font_->currentFont().family();
    o.fontSize = fontSize_->value(); o.flatten = flatten_->isChecked(); return o;
}

double contactSheetCaptionHeight(const ContactSheetOptions& options)
{
    if (!options.captions) return 0;
    const double pixels = std::ceil(options.fontSize * options.resolution / 72.0);
    if (!std::isfinite(pixels) || pixels > std::numeric_limits<int>::max())
        return std::numeric_limits<double>::infinity();
    QFont font(options.font);
    font.setPixelSize(qMax(1, static_cast<int>(pixels)));
    return std::ceil(QFontMetricsF(font).height()) + 2;
}

QString ContactSheetDialog::validate(const ContactSheetOptions& o)
{
    if (o.folder.trimmed().isEmpty() || !QDir(o.folder).exists()) return tr("Choose an existing folder.");
    if (!std::isfinite(o.width) || !std::isfinite(o.height) || !std::isfinite(o.resolution)
        || !std::isfinite(o.horizontalGap) || !std::isfinite(o.verticalGap) || !std::isfinite(o.fontSize)
        || o.width <= 0 || o.height <= 0 || o.resolution <= 0 || o.resolution > 65535 || o.columns <= 0 || o.rows <= 0
        || o.horizontalGap < 0 || o.verticalGap < 0 || (o.captions && o.fontSize <= 0))
        return tr("Enter positive document and grid dimensions.");
    const double w = std::round(o.width * o.resolution), h = std::round(o.height * o.resolution);
    if (!std::isfinite(w) || !std::isfinite(h) || w > std::numeric_limits<int>::max() || h > std::numeric_limits<int>::max())
        return tr("The document dimensions are too large.");
    const double hg = o.autoSpacing ? 0 : o.horizontalGap, vg = o.autoSpacing ? 0 : o.verticalGap;
    const double cellW = (w - hg * (o.columns - 1)) / o.columns;
    const double cellH = (h - vg * (o.rows - 1)) / o.rows;
    if (cellW < 1 || cellH < 1 || (o.captions && cellH <= contactSheetCaptionHeight(o)))
        return tr("The grid and captions do not fit on the page.");
    return {};
}

} // namespace pictura

#include "moc_automate_generators_dialog.cpp"
