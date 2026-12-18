#include "color_library_dialog.h"

#include "api/engine_bridge.h"
#include "dialogs.h"
#include "panels/color_swatch_widget.h"
#include "theme.h"

#include <QtCore/QString>
#include <QtGui/QIcon>
#include <QtGui/QPainter>
#include <QtGui/QPixmap>
#include <QtWidgets/QComboBox>
#include <QtWidgets/QHBoxLayout>
#include <QtWidgets/QLabel>
#include <QtWidgets/QLineEdit>
#include <QtWidgets/QListWidget>
#include <QtWidgets/QMessageBox>
#include <QtWidgets/QPushButton>
#include <QtWidgets/QVBoxLayout>

namespace pictura {

namespace {

constexpr int kInkRole = Qt::UserRole;
constexpr int kNameRole = Qt::UserRole + 1;
constexpr int kRgbRole = Qt::UserRole + 2;

QColor colorFromRgb(quint32 rgb)
{
    return QColor::fromRgb(QRgb(rgb | 0xff000000u));
}

QIcon patchIcon(const QColor& color)
{
    QPixmap pixmap(18, 18);
    pixmap.fill(Qt::transparent);
    QPainter painter(&pixmap);
    painter.fillRect(QRect(1, 1, 16, 16), color);
    painter.setPen(Theme::tokenColor(QStringLiteral("border")));
    painter.drawRect(QRect(1, 1, 15, 15));
    return QIcon(pixmap);
}

} // namespace

ColorLibraryDialog::ColorLibraryDialog(const QColor& current, QWidget* parent)
    : QDialog(parent)
    , m_current(current.toRgb())
{
    setObjectName(QStringLiteral("colorLibraryDialog"));
    setWindowTitle(tr("Color Libraries"));
    setModal(true);

    auto* root = new QVBoxLayout(this);
    root->setContentsMargins(12, 12, 12, 12);
    root->setSpacing(8);

    auto* top = new QHBoxLayout();
    top->addWidget(new QLabel(tr("Book:"), this));
    m_book = new QComboBox(this);
    m_book->setObjectName(QStringLiteral("colorLibraryBook"));
    m_book->setMinimumWidth(240);
    top->addWidget(m_book, 1);
    auto* load = new QPushButton(tr("Load Book..."), this);
    load->setObjectName(QStringLiteral("colorLibraryLoadBook"));
    top->addWidget(load);
    root->addLayout(top);

    auto* inkRow = new QHBoxLayout();
    inkRow->addWidget(new QLabel(tr("Ink Number:"), this));
    m_ink = new QLineEdit(this);
    m_ink->setObjectName(QStringLiteral("colorLibraryInk"));
    inkRow->addWidget(m_ink, 1);
    root->addLayout(inkRow);

    m_patches = new QListWidget(this);
    m_patches->setObjectName(QStringLiteral("colorLibraryPatches"));
    m_patches->setIconSize(QSize(18, 18));
    m_patches->setUniformItemSizes(true);
    m_patches->setMinimumSize(380, 300);
    root->addWidget(m_patches, 1);

    auto* previewRow = new QHBoxLayout();
    m_preview = new ColorSwatchWidget(this);
    m_preview->setObjectName(QStringLiteral("colorLibraryPreview"));
    m_preview->setFixedSize(44, 44);
    m_preview->setFlat(true);
    m_preview->setFocusPolicy(Qt::NoFocus);
    previewRow->addWidget(m_preview);
    m_name = new QLabel(this);
    m_name->setObjectName(QStringLiteral("colorLibraryName"));
    m_name->setWordWrap(true);
    previewRow->addWidget(m_name, 1);
    root->addLayout(previewRow);

    auto* buttons = new QHBoxLayout();
    buttons->addStretch(1);
    m_ok = new QPushButton(tr("OK"), this);
    m_ok->setObjectName(QStringLiteral("colorLibraryOk"));
    m_ok->setDefault(true);
    auto* cancel = new QPushButton(tr("Cancel"), this);
    cancel->setObjectName(QStringLiteral("colorLibraryCancel"));
    buttons->addWidget(m_ok);
    buttons->addWidget(cancel);
    root->addLayout(buttons);

    connect(m_book, &QComboBox::currentIndexChanged, this, &ColorLibraryDialog::onBookChanged);
    connect(m_ink, &QLineEdit::textEdited, this, &ColorLibraryDialog::onInkEdited);
    connect(m_patches, &QListWidget::currentRowChanged, this, &ColorLibraryDialog::onPatchChanged);
    connect(load, &QPushButton::clicked, this, &ColorLibraryDialog::loadBook);
    connect(m_ok, &QPushButton::clicked, this, &QDialog::accept);
    connect(cancel, &QPushButton::clicked, this, &QDialog::reject);

    populateBooks(-1);
}

void ColorLibraryDialog::populateBooks(int selectIndex)
{
    const auto books = color_books();
    m_book->blockSignals(true);
    m_book->clear();
    for (int i = 0; i < int(books.size()); ++i) {
        const ColorBookRow& row = books[i];
        m_book->addItem(row.name, i);
        m_book->setItemData(i, row.description, Qt::ToolTipRole);
    }
    m_book->blockSignals(false);

    if (m_book->count() == 0) {
        m_ok->setEnabled(false);
        m_ink->setEnabled(false);
        m_patches->setEnabled(false);
        m_name->setText(
            tr("No color books are available. Use Load Book to import an Adobe Color Book (.acb)."));
        updatePreview(-1);
        return;
    }

    m_ok->setEnabled(true);
    m_ink->setEnabled(true);
    m_patches->setEnabled(true);
    const int index = selectIndex >= 0 && selectIndex < m_book->count() ? selectIndex : 0;
    m_book->setCurrentIndex(index);
    onBookChanged(index);
}

void ColorLibraryDialog::onBookChanged(int comboIndex)
{
    m_updating = true;
    m_patches->clear();
    m_ink->clear();
    const int bookIndex = m_book->itemData(comboIndex).toInt();
    const auto entries = color_book_entries(bookIndex);
    for (int i = 0; i < int(entries.size()); ++i) {
        const ColorBookEntry& entry = entries[i];
        const QColor color = colorFromRgb(entry.rgb);
        const QString ink = entry.ink_number;
        const QString name = entry.name;
        auto* item = new QListWidgetItem(patchIcon(color),
                                         name.isEmpty() ? ink : QStringLiteral("%1  %2").arg(ink, name),
                                         m_patches);
        item->setData(kInkRole, ink);
        item->setData(kNameRole, name);
        item->setData(kRgbRole, quint32(entry.rgb));
        item->setToolTip(name.isEmpty() ? ink : QStringLiteral("%1 — %2").arg(ink, name));
    }
    m_updating = false;

    if (m_patches->count() == 0) {
        m_ok->setEnabled(false);
        updatePreview(-1);
        m_name->setText(tr("This color book has no usable colors."));
        return;
    }
    m_ok->setEnabled(true);
    selectNearest();
}

void ColorLibraryDialog::selectNearest()
{
    const int comboIndex = m_book->currentIndex();
    if (comboIndex < 0) {
        return;
    }
    const int bookIndex = m_book->itemData(comboIndex).toInt();
    const int nearest = color_book_nearest(bookIndex, m_current.red(), m_current.green(),
                                           m_current.blue());
    if (nearest >= 0 && nearest < m_patches->count()) {
        m_patches->setCurrentRow(nearest);
        m_patches->scrollToItem(m_patches->item(nearest));
    }
}

void ColorLibraryDialog::onInkEdited(const QString& text)
{
    const QString needle = text.trimmed();
    if (needle.isEmpty()) {
        return;
    }
    int exactInk = -1;
    int exactName = -1;
    int prefixInk = -1;
    int prefixName = -1;
    for (int row = 0; row < m_patches->count(); ++row) {
        const QListWidgetItem* item = m_patches->item(row);
        const QString ink = item->data(kInkRole).toString();
        const QString name = item->data(kNameRole).toString();
        if (exactInk < 0 && ink.compare(needle, Qt::CaseInsensitive) == 0) {
            exactInk = row;
        }
        if (exactName < 0 && name.compare(needle, Qt::CaseInsensitive) == 0) {
            exactName = row;
        }
        if (prefixInk < 0 && ink.startsWith(needle, Qt::CaseInsensitive)) {
            prefixInk = row;
        }
        if (prefixName < 0 && name.startsWith(needle, Qt::CaseInsensitive)) {
            prefixName = row;
        }
    }
    const int match = exactInk >= 0 ? exactInk
        : exactName >= 0            ? exactName
        : prefixInk >= 0            ? prefixInk
        : prefixName;
    if (match < 0) {
        m_updating = true;
        m_patches->setCurrentRow(-1);
        m_updating = false;
        updatePreview(-1);
        m_ok->setEnabled(false);
        return;
    }
    m_ok->setEnabled(true);
    m_updating = true;
    m_patches->setCurrentRow(match);
    m_updating = false;
    m_patches->scrollToItem(m_patches->item(match));
    updatePreview(match);
}

void ColorLibraryDialog::onPatchChanged(int row)
{
    updatePreview(row);
    if (!m_updating && row >= 0) {
        m_ink->setText(m_patches->item(row)->data(kInkRole).toString());
    }
}

void ColorLibraryDialog::updatePreview(int row)
{
    if (row < 0 || row >= m_patches->count()) {
        m_preview->setColor(QColor());
        if (m_name && m_book && m_book->count() > 0) {
            m_name->clear();
        }
        return;
    }
    const QListWidgetItem* item = m_patches->item(row);
    const QString ink = item->data(kInkRole).toString();
    const QString name = item->data(kNameRole).toString();
    m_preview->setColor(colorFromRgb(item->data(kRgbRole).toUInt()));
    m_name->setText(name.isEmpty() ? ink : QStringLiteral("%1 — %2").arg(ink, name));
}

void ColorLibraryDialog::loadBook()
{
    const QString path = getOpenFileName(this, tr("Load Color Book"), defaultFileDialogDirectory(),
                                         QStringList{tr("Adobe Color Books (*.acb)")});
    if (path.isEmpty()) {
        return;
    }
    const ColorBookLoadResult result = color_book_load(path);
    if (!result.error.isEmpty()) {
        QMessageBox::warning(this, tr("Load Color Book"), result.error);
        return;
    }
    populateBooks(result.index);
}

SpotSelection ColorLibraryDialog::selection() const
{
    const int row = m_patches ? m_patches->currentRow() : -1;
    if (row < 0 || row >= m_patches->count()) {
        return {};
    }
    const QListWidgetItem* item = m_patches->item(row);
    return {
        colorFromRgb(item->data(kRgbRole).toUInt()),
        m_book->currentText(),
        item->data(kInkRole).toString(),
        item->data(kNameRole).toString(),
    };
}

QString ColorLibraryDialog::selectedBookName() const
{
    return selection().book;
}

QString ColorLibraryDialog::selectedInkNumber() const
{
    return selection().inkNumber;
}

QString ColorLibraryDialog::selectedName() const
{
    return selection().name;
}

QColor ColorLibraryDialog::selectedColor() const
{
    return selection().color;
}

} // namespace pictura

#include "moc_color_library_dialog.cpp"
