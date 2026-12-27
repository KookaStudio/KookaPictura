#include "accessibility.h"
#include <QtGui/QKeyEvent>
#include "document_tile_host.h"

#include "document_float_window.h"
#include "tab_spinner.h"

#include <QtGui/QContextMenuEvent>
#include <QtGui/QMouseEvent>
#include <QtWidgets/QGridLayout>
#include <QtWidgets/QHBoxLayout>
#include <QtWidgets/QVBoxLayout>

#include <cmath>

namespace pictura {

namespace {

// The pane header: a press activates the window, a right-click asks for the
// header menu. Panes have a fixed place, so the header does not drag.
class DocumentTileHeader : public QWidget {
public:
    explicit DocumentTileHeader(DocumentTilePane* pane)
        : QWidget(pane), pane_(pane)
    {
        setFocusPolicy(Qt::TabFocus);
        accessibility::setPaintedRole(this, QAccessible::TitleBar);
        setAccessibleName(tr("Activate tiled document"));
        setObjectName(QStringLiteral("documentTileHeader"));
        setAttribute(Qt::WA_StyledBackground, true);
        setFixedHeight(DocumentFloatWindow::kHeaderHeight);
    }

protected:
    void keyPressEvent(QKeyEvent* event) override
    {
        if ((event->key() == Qt::Key_Space || event->key() == Qt::Key_Return) && pane_->onActivated)
            pane_->onActivated();
        else
            QWidget::keyPressEvent(event);
    }

    void mousePressEvent(QMouseEvent* event) override
    {
        if (pane_->onActivated) {
            pane_->onActivated();
        }
        event->accept();
    }

    void contextMenuEvent(QContextMenuEvent* event) override
    {
        if (pane_->onContextMenu) {
            pane_->onContextMenu(event->globalPos());
        }
        event->accept();
    }

private:
    DocumentTilePane* pane_;
};

} // namespace

DocumentTilePane::DocumentTilePane(QWidget* parent)
    : QWidget(parent)
{
    setObjectName(QStringLiteral("documentTilePane"));
    setAttribute(Qt::WA_StyledBackground, true);
    // The grid shares the host by stretch alone, so every pane gets the same
    // share whatever its page would prefer.
    setSizePolicy(QSizePolicy::Ignored, QSizePolicy::Ignored);

    layout_ = new QVBoxLayout(this);
    layout_->setContentsMargins(0, 0, 0, 0);
    layout_->setSpacing(0);

    header_ = new DocumentTileHeader(this);
    auto* headerLayout = new QHBoxLayout(header_);
    headerLayout->setContentsMargins(8, 0, 4, 0);
    headerLayout->setSpacing(4);
    title_ = new DocumentWindowTitle(header_);
    title_->setObjectName(QStringLiteral("documentTileTitle"));
    headerLayout->addWidget(title_, 1);
    auto* close = new TabCloseButton(header_);
    close->setObjectName(QStringLiteral("documentTileClose"));
    close_ = close;
    // The frame closes the window on the next event-loop turn, so the button's
    // own click handler has returned before the pane goes away.
    connect(close, &TabCloseButton::closeRequested, this, [this]() {
        if (onCloseRequested) {
            onCloseRequested();
        }
    });
    headerLayout->addWidget(close);
    layout_->addWidget(header_);
}

void DocumentTilePane::setPage(QWidget* page)
{
    if (!page) {
        return;
    }
    page_ = page;
    layout_->addWidget(page, 1);
    page->show();
}

QWidget* DocumentTilePane::takePage()
{
    QWidget* page = page_;
    page_ = nullptr;
    if (page) {
        layout_->removeWidget(page);
        page->setParent(nullptr);
    }
    return page;
}

QWidget* DocumentTilePane::headerTitle() const
{
    return title_;
}

void DocumentTilePane::setDocumentFocus(bool focused)
{
    setDocumentFocusStyle(title_, focused);
}

void DocumentTilePane::setLabel(const QString& label, bool dirty)
{
    title_->setFullText(label, dirty);
    header_->setAccessibleName(tr("Activate %1").arg(headerText()));
}

QString DocumentTilePane::headerText() const
{
    return title_->fullText();
}

QAbstractButton* DocumentTilePane::closeButton() const
{
    return close_;
}

void DocumentTilePane::setHeaderVisible(bool visible)
{
    header_->setVisible(visible);
}

DocumentTileHost::DocumentTileHost(QWidget* parent)
    : QWidget(parent)
{
    setObjectName(QStringLiteral("documentTileHost"));
    relayout();
}

DocumentTilePane* DocumentTileHost::addPane(QWidget* page)
{
    auto* pane = new DocumentTilePane(this);
    pane->setPage(page);
    panes_.append(pane);
    relayout();
    pane->show();
    return pane;
}

QWidget* DocumentTileHost::removePane(DocumentTilePane* pane)
{
    if (!panes_.removeOne(pane)) {
        return nullptr;
    }
    if (lead_ == pane) {
        lead_ = nullptr;
    }
    QWidget* page = pane->takePage();
    relayout();
    pane->hide();
    // The pane may be handling the event that removed it.
    pane->deleteLater();
    return page;
}

namespace {

struct Cell {
    int row = 0;
    int column = 0;
    int rowSpan = 1;
    int columnSpan = 1;
};

struct Block {
    int columns = 1;
    int rows = 1;
    int slotCount = 1;
    QList<Cell> cells;
};

Block blockFor(DocumentTileHost::Layout layout)
{
    using Layout = DocumentTileHost::Layout;
    switch (layout) {
    case Layout::TwoUpHorizontal:
        return {1, 2, 2, {{0, 0}, {1, 0}}};
    case Layout::TwoUpVertical:
        return {2, 1, 2, {{0, 0}, {0, 1}}};
    case Layout::ThreeUpHorizontal:
        return {1, 3, 3, {{0, 0}, {1, 0}, {2, 0}}};
    case Layout::ThreeUpVertical:
        return {3, 1, 3, {{0, 0}, {0, 1}, {0, 2}}};
    case Layout::ThreeUpStacked:
        return {2, 2, 3, {{0, 0, 2, 1}, {0, 1}, {1, 1}}};
    case Layout::FourUp:
        return {2, 2, 4, {{0, 0}, {0, 1}, {1, 0}, {1, 1}}};
    case Layout::SixUp:
        return {3, 2, 6, {{0, 0}, {0, 1}, {0, 2}, {1, 0}, {1, 1}, {1, 2}}};
    default:
        break;
    }
    return {};
}

int blockRowsFor(const Block& block, int count)
{
    int rows = 0;
    for (int i = 0; i < count; ++i) {
        const Cell& cell = block.cells.at(i % block.slotCount);
        rows = qMax(rows, (i / block.slotCount) * block.rows + cell.row + cell.rowSpan);
    }
    return rows;
}

} // namespace

int DocumentTileHost::columnCount() const
{
    const int count = int(panes_.size());
    if (count == 0) {
        return 0;
    }
    switch (layout_) {
    case Layout::Grid:
        return int(std::ceil(std::sqrt(double(count))));
    case Layout::TileAllVertically:
        return count;
    case Layout::TileAllHorizontally:
        return 1;
    default:
        return blockFor(layout_).columns;
    }
}

int DocumentTileHost::rowCount() const
{
    const int count = int(panes_.size());
    if (count == 0) {
        return 0;
    }
    switch (layout_) {
    case Layout::Grid: {
        const int columns = columnCount();
        return (count + columns - 1) / columns;
    }
    case Layout::TileAllVertically:
        return 1;
    case Layout::TileAllHorizontally:
        return count;
    default:
        return blockRowsFor(blockFor(layout_), count);
    }
}

void DocumentTileHost::setLayout(Layout layout, DocumentTilePane* lead)
{
    layout_ = layout;
    lead_ = layout == Layout::ThreeUpStacked ? lead : nullptr;
    relayout();
}

void DocumentTileHost::relayout()
{
    // A fresh grid, so rows and columns a larger tiling used leave no stretch
    // behind.
    delete grid_;
    grid_ = new QGridLayout(this);
    grid_->setContentsMargins(0, 0, 0, 0);
    grid_->setSpacing(1);

    // The lead pane occupies the stacked layout's large cell without moving it
    // in `panes_`, which stays in document order.
    QList<DocumentTilePane*> order = panes_;
    if (layout_ == Layout::ThreeUpStacked && lead_ && order.contains(lead_)) {
        order.removeOne(lead_);
        order.prepend(lead_);
    }
    const int count = int(order.size());
    if (count == 0) {
        return;
    }

    if (layout_ == Layout::Grid || layout_ == Layout::TileAllVertically
        || layout_ == Layout::TileAllHorizontally) {
        const int columns = columnCount();
        for (int i = 0; i < count; ++i) {
            grid_->addWidget(order.at(i), i / columns, i % columns);
        }
        for (int column = 0; column < columns; ++column) {
            grid_->setColumnStretch(column, 1);
        }
        const int rows = rowCount();
        for (int row = 0; row < rows; ++row) {
            grid_->setRowStretch(row, 1);
        }
        return;
    }

    const Block block = blockFor(layout_);
    int rows = 0;
    for (int i = 0; i < count; ++i) {
        const Cell& cell = block.cells.at(i % block.slotCount);
        const int row = (i / block.slotCount) * block.rows + cell.row;
        grid_->addWidget(order.at(i), row, cell.column, cell.rowSpan, cell.columnSpan);
        rows = qMax(rows, row + cell.rowSpan);
    }
    for (int column = 0; column < block.columns; ++column) {
        grid_->setColumnStretch(column, 1);
    }
    for (int row = 0; row < rows; ++row) {
        grid_->setRowStretch(row, 1);
    }
}

} // namespace pictura

#include "moc_document_tile_host.cpp"
