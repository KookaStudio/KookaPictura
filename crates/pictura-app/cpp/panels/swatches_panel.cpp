#include "swatches_panel.h"

#include "color_panel.h"
#include "preset_manager.h"
#include "preset_store.h"
#include "session.h"

#include <QtCore/QTimer>
#include <QtCore/QEvent>
#include <QtCore/QFileInfo>
#include <QtCore/QScopedValueRollback>
#include <QtGui/QAction>
#include <QtGui/QHelpEvent>
#include <QtGui/QMouseEvent>
#include <QtGui/QPaintEvent>
#include <QtGui/QPainter>
#include <QtWidgets/QHBoxLayout>
#include <QtWidgets/QInputDialog>
#include <QtWidgets/QLineEdit>
#include <QtWidgets/QMenu>
#include <QtWidgets/QMessageBox>
#include <QtWidgets/QScrollArea>
#include <QtWidgets/QToolButton>
#include <QtWidgets/QToolTip>
#include <QtWidgets/QVBoxLayout>

#include <algorithm>
#include <array>
#include <iterator>

namespace pictura {

namespace {

constexpr int kCell = 17;
constexpr int kGap = 1;
constexpr int kMargin = 2;

using DisplayMode = SwatchGrid::DisplayMode;
constexpr std::array<const char*, 5> kDisplayActions{
    "swatches.display.text",
    "swatches.display.smallThumbnail",
    "swatches.display.largeThumbnail",
    "swatches.display.smallList",
    "swatches.display.largeList",
};

int displayIndex(const QString& action)
{
    const auto found = std::find_if(kDisplayActions.cbegin(), kDisplayActions.cend(),
                                   [&action](const char* id) { return action == QLatin1String(id); });
    return found == kDisplayActions.cend() ? -1 : int(found - kDisplayActions.cbegin());
}

const QColor kMarkOuter(0x1e, 0x1e, 0x1e);
const QColor kMarkInner(0xff, 0xff, 0xff);

// The hues the current Kooka palette sweeps, in spectrum order.
struct Hue {
    int degrees;
    const char* name;
};

const Hue kHues[] = {
    {0, "Red"},         {30, "Orange"},      {60, "Yellow"},  {90, "Chartreuse"},
    {120, "Green"},     {150, "Spring"},     {180, "Cyan"},   {210, "Azure"},
    {240, "Blue"},      {270, "Violet"},     {300, "Magenta"}, {330, "Rose"},
};

} // namespace

SwatchGrid::SwatchGrid(QWidget* parent)
    : QWidget(parent)
{
    setObjectName(QStringLiteral("swatchGrid"));
    setSwatches(defaultSwatches());
    setMouseTracking(true);
}

QList<Swatch> SwatchGrid::defaultSwatches()
{
    QList<Swatch> out;
    const auto add = [&out](const QColor& color, const QString& name) {
        out.append({color, name});
    };

    const int columns = int(std::size(kHues));
    for (int col = 0; col < columns; ++col) {
        const Hue& hue = kHues[col];
        add(QColor::fromHsv(hue.degrees, 255, 255), QObject::tr(hue.name));
    }
    for (int col = 0; col < columns; ++col) {
        const Hue& hue = kHues[col];
        add(QColor::fromHsv(hue.degrees, 130, 255),
            QObject::tr("Light %1").arg(QObject::tr(hue.name)));
    }
    for (int col = 0; col < columns; ++col) {
        const Hue& hue = kHues[col];
        add(QColor::fromHsv(hue.degrees, 255, 160),
            QObject::tr("Dark %1").arg(QObject::tr(hue.name)));
    }
    for (int col = 0; col < columns; ++col) {
        const int gray = col * 255 / (columns - 1);
        const QString name = col == 0       ? QObject::tr("Black")
                             : col == columns - 1 ? QObject::tr("White")
                                                  : QObject::tr("%1% Gray").arg(100 - col * 100 / (columns - 1));
        add(QColor(gray, gray, gray), name);
    }
    return out;
}

void SwatchGrid::setSwatches(QList<Swatch> swatches)
{
    const quint64 selectedId = current_ >= 0 ? swatches_.at(current_).presetId : 0;
    swatches_ = std::move(swatches);
    current_ = -1;
    if (selectedId != 0) {
        const auto selected = std::find_if(swatches_.cbegin(), swatches_.cend(),
            [selectedId](const Swatch& swatch) { return swatch.presetId == selectedId; });
        if (selected != swatches_.cend()) {
            current_ = int(selected - swatches_.cbegin());
        }
    }
    updateGeometry();
    update();
    emit countChanged();
    emit currentChanged(current_);
}

void SwatchGrid::setPresetIds(const QList<quint64>& ids)
{
    for (qsizetype i = 0; i < swatches_.size() && i < ids.size(); ++i) swatches_[i].presetId = ids[i];
}

void SwatchGrid::addSwatch(const Swatch& swatch)
{
    swatches_.append(swatch);
    current_ = int(swatches_.size()) - 1;
    updateGeometry();
    update();
    emit countChanged();
    emit currentChanged(current_);
}

bool SwatchGrid::removeSwatch(int index)
{
    if (index < 0 || index >= swatches_.size()) {
        return false;
    }
    swatches_.removeAt(index);
    // Hold the place rather than the index: deleting a run keeps taking the
    // next one along, and the last deletion marks what is now the end.
    current_ = swatches_.isEmpty() ? -1 : qMin(index, int(swatches_.size()) - 1);
    updateGeometry();
    update();
    emit countChanged();
    emit currentChanged(current_);
    return true;
}

void SwatchGrid::renameSwatch(int index, const QString& name)
{
    if (index >= 0 && index < swatches_.size()) {
        swatches_[index].name = name;
        update(cellRect(index));
    }
}

void SwatchGrid::setDisplayMode(DisplayMode mode)
{
    if (displayMode_ != mode) {
        displayMode_ = mode;
        updateGeometry();
        update();
    }
}

bool SwatchGrid::gridLayout() const
{
    return displayMode_ == DisplayMode::SmallThumbnail || displayMode_ == DisplayMode::LargeThumbnail;
}

int SwatchGrid::cellSide() const
{
    return displayMode_ == DisplayMode::LargeThumbnail || displayMode_ == DisplayMode::LargeList
        ? 30 : kCell;
}

int SwatchGrid::rowHeight() const
{
    return gridLayout() ? cellSide() : qMax(cellSide(), fontMetrics().height() + 4);
}

QString SwatchGrid::nextSwatchName() const
{
    const QString prefix = tr("Swatch ");
    int next = 1;
    for (const Swatch& swatch : swatches_) {
        if (!swatch.name.startsWith(prefix)) {
            continue;
        }
        bool ok = false;
        const int number = swatch.name.mid(prefix.size()).toInt(&ok);
        if (ok) {
            next = qMax(next, number + 1);
        }
    }
    return tr("Swatch %1").arg(next);
}

int SwatchGrid::columnsForWidth(int width) const
{
    if (!gridLayout()) {
        return 1;
    }
    const int usable = width - kMargin * 2 + kGap;
    return qMax(1, usable / (cellSide() + kGap));
}

int SwatchGrid::columns() const { return columnsForWidth(width()); }

int SwatchGrid::heightFor(int width) const
{
    const int across = columnsForWidth(width);
    const int rows = (int(swatches_.size()) + across - 1) / across;
    return kMargin * 2 + rows * (rowHeight() + kGap);
}

QSize SwatchGrid::sizeHint() const
{
    return QSize(kMargin * 2 + cellSide() * 8 + kGap * 7, heightFor(width()));
}

QSize SwatchGrid::minimumSizeHint() const
{
    return QSize(kMargin * 2 + cellSide(), heightFor(width()));
}

QRect SwatchGrid::cellRect(int index) const
{
    const int across = columns();
    const int row = index / across;
    const int top = kMargin + row * (rowHeight() + kGap);
    if (!gridLayout()) {
        return QRect(kMargin, top, qMax(0, width() - 2 * kMargin), rowHeight());
    }
    const int column = index % across;
    const int side = cellSide();
    return QRect(kMargin + column * (side + kGap), top, side, side);
}

int SwatchGrid::indexAt(const QPoint& pos) const
{
    if (swatches_.isEmpty()) {
        return -1;
    }
    const int across = columns();
    const int column = gridLayout() ? (pos.x() - kMargin) / (cellSide() + kGap) : 0;
    const int row = (pos.y() - kMargin) / (rowHeight() + kGap);
    if (pos.x() < kMargin || pos.y() < kMargin || column >= across) {
        return -1;
    }
    const int index = row * across + column;
    if (index < 0 || index >= swatches_.size()) {
        return -1;
    }
    // Inside the square, not the gap past it; treating the gap as a hit makes
    // the grid's edges feel sloppy.
    return cellRect(index).contains(pos) ? index : -1;
}

void SwatchGrid::resizeEvent(QResizeEvent* event)
{
    QWidget::resizeEvent(event);
    updateGeometry();
}

void SwatchGrid::paintEvent(QPaintEvent* event)
{
    QPainter painter(this);
    const int pitch = rowHeight() + kGap;
    const int across = columns();
    const int first = qMax(0, (event->rect().top() - kMargin) / pitch) * across;
    const int pastLast = qMin(int(swatches_.size()),
        ((event->rect().bottom() - kMargin) / pitch + 1) * across);
    for (int i = first; i < pastLast; ++i) {
        const QRect cell = cellRect(i);
        const Swatch& swatch = swatches_.at(i);
        const bool current = i == current_;
        if (gridLayout()) {
            painter.fillRect(cell, swatch.color);
            painter.setPen(QPen(QColor(0, 0, 0, 90), 1));
            painter.drawRect(cell.adjusted(0, 0, -1, -1));
            if (current) {
                painter.setPen(QPen(kMarkOuter, 1));
                painter.drawRect(cell.adjusted(0, 0, -1, -1));
                painter.setPen(QPen(kMarkInner, 1));
                painter.drawRect(cell.adjusted(1, 1, -2, -2));
            }
            continue;
        }
        if (current) {
            painter.fillRect(cell, palette().highlight());
        }
        QRect text = cell.adjusted(4, 0, -4, 0);
        if (displayMode_ != DisplayMode::TextOnly) {
            const int chip = cellSide() - 4;
            const QRect colorRect(text.left(), cell.top() + (cell.height() - chip) / 2, chip, chip);
            painter.fillRect(colorRect, swatch.color);
            painter.setPen(QPen(QColor(0, 0, 0, 90), 1));
            painter.drawRect(colorRect.adjusted(0, 0, -1, -1));
            text.setLeft(colorRect.right() + 6);
        }
        painter.setPen(current ? palette().highlightedText().color() : palette().text().color());
        painter.drawText(text, Qt::AlignVCenter | Qt::TextSingleLine,
                         fontMetrics().elidedText(swatch.name, Qt::ElideRight, qMax(0, text.width())));
    }
}

void SwatchGrid::mousePressEvent(QMouseEvent* event)
{
    if (event->button() != Qt::LeftButton) {
        QWidget::mousePressEvent(event);
        return;
    }
    const int index = indexAt(event->pos());
    if (index < 0) {
        // CS6 fills the empty space past the last swatch with a paint bucket.
        emit newSwatchRequested();
        return;
    }
    if (event->modifiers() & Qt::AltModifier) {
        removeSwatch(index);
        return;
    }
    current_ = index;
    update();
    emit currentChanged(current_);
    if (event->modifiers() & Qt::ControlModifier) {
        emit backgroundPicked(swatches_.at(index).color);
    } else {
        emit foregroundPicked(swatches_.at(index).color);
    }
}

void SwatchGrid::mouseDoubleClickEvent(QMouseEvent* event)
{
    const int index = indexAt(event->position().toPoint());
    if (index >= 0 && event->button() == Qt::LeftButton && event->modifiers() == Qt::NoModifier) {
        emit renameSwatchRequested(index);
        return;
    }
    QWidget::mouseDoubleClickEvent(event);
}

bool SwatchGrid::event(QEvent* event)
{
    if (event->type() == QEvent::ToolTip) {
        auto* help = static_cast<QHelpEvent*>(event);
        const int index = indexAt(help->pos());
        if (index >= 0) {
            QToolTip::showText(help->globalPos(), swatches_.at(index).name, this);
        } else {
            QToolTip::hideText();
            event->ignore();
        }
        return true;
    }
    return QWidget::event(event);
}

SwatchesPanel::SwatchesPanel(ColorState* state, QWidget* parent)
    : QWidget(parent)
    , state_(state)
{
    auto* root = new QVBoxLayout(this);
    root->setContentsMargins(0, 0, 0, 0);
    root->setSpacing(0);

    grid_ = new SwatchGrid(this);
    grid_->setDisplayMode(DisplayMode(qBound(0, loadSession().swatchesDisplayMode, 4)));
    auto* scroll = new QScrollArea(this);
    scroll->setObjectName(QStringLiteral("swatchScroll"));
    scroll->setWidget(grid_);
    scroll->setWidgetResizable(true);
    scroll->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    scroll->setFrameShape(QFrame::NoFrame);
    scroll->setAlignment(Qt::AlignTop | Qt::AlignLeft);
    root->addWidget(scroll, 1);

    auto* footer = new QWidget(this);
    footer->setObjectName(QStringLiteral("panelFooter"));
    auto* footerLayout = new QHBoxLayout(footer);
    footerLayout->setContentsMargins(4, 2, 4, 2);
    footerLayout->setSpacing(2);
    footerLayout->addStretch(1);

    auto makeButton = [&](const QString& glyph, const QString& tip, const QString& name) {
        auto* button = new QToolButton(footer);
        button->setObjectName(name);
        button->setText(glyph);
        button->setToolTip(tip);
        button->setAutoRaise(true);
        footerLayout->addWidget(button);
        return button;
    };
    auto* newButton = makeButton(QStringLiteral("+"),
                                 tr("Create a new swatch from the foreground color"),
                                 QStringLiteral("swatchesNew"));
    deleteButton_ = makeButton(QStringLiteral("\u2212"), tr("Delete the marked swatch"),
                               QStringLiteral("swatchesDelete"));
    root->addWidget(footer);

    connect(newButton, &QToolButton::clicked, this, &SwatchesPanel::addSwatchFromForeground);
    connect(deleteButton_, &QToolButton::clicked, this, &SwatchesPanel::deleteCurrentSwatch);
    connect(grid_, &SwatchGrid::newSwatchRequested, this,
            &SwatchesPanel::addSwatchFromForeground);
    connect(grid_, &SwatchGrid::renameSwatchRequested, this, &SwatchesPanel::renameSwatch);
    connect(grid_, &SwatchGrid::currentChanged, this,
            [this](int index) { deleteButton_->setEnabled(index >= 0); });
    deleteButton_->setEnabled(grid_->current() >= 0);

    if (state_) {
        connect(grid_, &SwatchGrid::foregroundPicked, state_, &ColorState::setForeground);
        connect(grid_, &SwatchGrid::backgroundPicked, state_, &ColorState::setBackground);
    }

    grid_->setContextMenuPolicy(Qt::CustomContextMenu);
    connect(grid_, &QWidget::customContextMenuRequested, this, &SwatchesPanel::showContextMenu);
}

void SwatchesPanel::addSwatchFromForeground()
{
    const QColor color = state_ ? state_->foreground() : QColor(Qt::black);
    grid_->addSwatch({color, grid_->nextSwatchName()});
}

void SwatchesPanel::deleteCurrentSwatch() { grid_->removeSwatch(grid_->current()); }

void SwatchesPanel::resetSwatches() { grid_->setSwatches(SwatchGrid::defaultSwatches()); }

void SwatchesPanel::attachPresetStore(PresetStore& store)
{
    presets_ = &store;
    refreshPresetGrid();
    connect(&store, &PresetStore::changed, this, [this](int type) {
        if (type == int(PresetType::Swatches) && !updatingPresets_) {
            refreshPresetGrid();
        }
    });
    connect(grid_, &SwatchGrid::countChanged, this, [this] {
        if (updatingPresets_) {
            return;
        }
        const QScopedValueRollback guard(updatingPresets_, true);
        auto prior = presets_->rows(PresetType::Swatches);
        PresetRows rows;
        for (const auto& swatch : grid_->swatches()) {
            const auto it = std::find_if(prior.begin(), prior.end(), [&](const auto& entry) {
                return swatch.presetId != 0 && entry.id == swatch.presetId;
            });
            if (it == prior.end()) {
                rows.push_back(makeSwatchPreset(swatch.name, swatch.color));
            } else {
                rows.push_back(*it);
                prior.erase(it);
            }
        }
        QString error;
        if (!presets_->replace(PresetType::Swatches, std::move(rows), &error)) {
            refreshPresetGrid();
            QMessageBox::warning(this, tr("Swatches"), error);
        } else {
            QList<quint64> ids;
            for (const auto& row : presets_->rows(PresetType::Swatches)) ids.push_back(row.id);
            grid_->setPresetIds(ids);
        }
    });
}

void SwatchesPanel::refreshPresetGrid()
{
    const QScopedValueRollback guard(updatingPresets_, true);
    QList<Swatch> colors;
    for (const auto& row : presets_->rows(PresetType::Swatches)) {
        colors.push_back({row.color, row.name, row.id});
    }
    grid_->setSwatches(std::move(colors));
}

void SwatchesPanel::setDisplayMode(DisplayMode mode)
{
    if (grid_->displayMode() == mode) {
        return;
    }
    grid_->setDisplayMode(mode);
    auto session = loadSession();
    session.swatchesDisplayMode = int(mode);
    saveSession(session);
}

void SwatchesPanel::renameSwatch(int index)
{
    if (index < 0 || index >= grid_->swatches().size()) {
        return;
    }
    const Swatch selected = grid_->swatches().at(index);
    bool accepted = false;
    const QString name = QInputDialog::getText(this, tr("Rename Swatch"), tr("Name:"),
        QLineEdit::Normal, selected.name, &accepted).trimmed();
    if (!accepted || name.isEmpty() || name == selected.name) {
        return;
    }
    if (!presets_) {
        grid_->renameSwatch(index, name);
        return;
    }
    auto rows = presets_->rows(PresetType::Swatches);
    const auto row = std::find_if(rows.begin(), rows.end(), [&selected](const PresetRow& entry) {
        return selected.presetId != 0 && entry.id == selected.presetId;
    });
    if (row == rows.end()) {
        return;
    }
    row->name = name;
    QString error;
    if (!presets_->replace(PresetType::Swatches, std::move(rows), &error)) {
        QMessageBox::warning(this, tr("Swatches"), error);
    }
}

void SwatchesPanel::runPresetCommand(const QString& action)
{
    if (const int index = displayIndex(action); index >= 0) {
        setDisplayMode(DisplayMode(index));
        return;
    }
    // The panel menu triggers this inside its popup loop. A dialog loop, and a
    // native file panel inside it, nested there left the menu button dead on
    // macOS once both closed (#1784); start once the menu has unwound.
    QTimer::singleShot(0, this, [this, action] {
        openPresetManager(window(), PresetType::Swatches, action);
    });
}

void SwatchesPanel::updatePanelMenu(QMenu* menu)
{
    for (QAction* action : menu->findChildren<QAction*>()) {
        const int index = displayIndex(action->data().toString());
        if (index >= 0) {
            action->setChecked(DisplayMode(index) == grid_->displayMode());
        }
    }

    for (QAction* action : menu->actions()) {
        if (action->property("swatchesLibrary").toBool()) {
            menu->removeAction(action);
            if (auto* submenu = action->menu()) {
                submenu->deleteLater();
            } else {
                action->deleteLater();
            }
        }
    }
    const auto files = discoveredPresetFiles(PresetType::Swatches);
    if (!files.isEmpty()) {
        QAction* separator = menu->addSeparator();
        separator->setProperty("swatchesLibrary", true);
    }
    for (const QString& file : files) {
        QMenu* library = menu->addMenu(QFileInfo(file).completeBaseName());
        library->menuAction()->setProperty("swatchesLibrary", true);
        library->addAction(tr("Append"), this,
                           [this, file] { runPresetCommand(QStringLiteral("append:") + file); });
        library->addAction(tr("Replace"), this,
                           [this, file] { runPresetCommand(QStringLiteral("replace:") + file); });
    }
}

void SwatchesPanel::showContextMenu(const QPoint& at)
{
    QMenu menu(this);
    QAction* add = menu.addAction(tr("New Swatch"));
    connect(add, &QAction::triggered, this, &SwatchesPanel::addSwatchFromForeground);
    const int target = grid_->indexAt(at);
    const quint64 targetId = target >= 0 ? grid_->swatches().at(target).presetId : 0;
    QAction* rename = menu.addAction(tr("Rename Swatch…"));
    rename->setEnabled(target >= 0);
    connect(rename, &QAction::triggered, this, [this, target, targetId] {
        if (targetId == 0) {
            renameSwatch(target);
            return;
        }
        const auto& swatches = grid_->swatches();
        const auto item = std::find_if(swatches.cbegin(), swatches.cend(),
            [targetId](const Swatch& swatch) { return swatch.presetId == targetId; });
        if (item != swatches.cend()) {
            renameSwatch(int(item - swatches.cbegin()));
        }
    });
    QAction* remove = menu.addAction(tr("Delete Swatch"));
    remove->setEnabled(grid_->current() >= 0);
    connect(remove, &QAction::triggered, this, &SwatchesPanel::deleteCurrentSwatch);
    menu.addSeparator();
    QAction* reset = menu.addAction(tr("Reset Swatches"));
    connect(reset, &QAction::triggered, this, [this] {
        if (presets_) {
            runPresetCommand(QStringLiteral("swatches.reset"));
        } else {
            resetSwatches();
        }
    });
    menu.exec(grid_->mapToGlobal(at));
}

} // namespace pictura

#include "moc_swatches_panel.cpp"
