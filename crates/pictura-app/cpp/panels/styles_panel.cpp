#include "styles_panel.h"
#include "../commands.h"

#include "api/layers_bridge.h"
#include "new_style_dialog.h"
#include "preset_manager.h"

#include <QtCore/QFileInfo>
#include <QtCore/QMimeData>
#include <QtCore/QScopedValueRollback>
#include <QtCore/QTimer>
#include <QtGui/QAction>
#include <QtGui/QDrag>
#include <QtGui/QImage>
#include <QtGui/QMouseEvent>
#include <QtGui/QPixmap>
#include <QtWidgets/QApplication>
#include <QtWidgets/QHBoxLayout>
#include <QtWidgets/QInputDialog>
#include <QtWidgets/QLineEdit>
#include <QtWidgets/QListWidget>
#include <QtWidgets/QMenu>
#include <QtWidgets/QMessageBox>
#include <QtWidgets/QToolButton>
#include <QtWidgets/QVBoxLayout>

#include <cstdint>

namespace pictura {

namespace {

constexpr int kThumbnailPixels = 64;
constexpr int kNameRole = Qt::UserRole + 1;

::rust::Slice<const std::uint8_t> bytes(const QByteArray& data)
{
    return {reinterpret_cast<const std::uint8_t*>(data.constData()), size_t(data.size())};
}

QString modeId(StylesPanel::DisplayMode mode)
{
    switch (mode) {
    case StylesPanel::DisplayMode::TextOnly: return QStringLiteral("styles.display.text");
    case StylesPanel::DisplayMode::SmallThumbnail: return QStringLiteral("styles.display.smallThumbnail");
    case StylesPanel::DisplayMode::LargeThumbnail: return QStringLiteral("styles.display.largeThumbnail");
    case StylesPanel::DisplayMode::SmallList: return QStringLiteral("styles.display.smallList");
    case StylesPanel::DisplayMode::LargeList: return QStringLiteral("styles.display.largeList");
    }
    return {};
}

} // namespace

int applyStylePreset(PictureView& view, const QStringList& paths, const QByteArray& native,
                     bool append)
{
    if (paths.isEmpty() || native.isEmpty()) {
        return 0;
    }
    return style_preset_apply(view, paths, bytes(native), append);
}

StylesPanel::StylesPanel(QWidget* parent)
    : PanelContent(parent)
{
    auto* root = new QVBoxLayout(this);
    // A small inset keeps the white thumbnails off the panel edge.
    root->setContentsMargins(4, 4, 4, 0);
    root->setSpacing(0);

    list_ = new QListWidget(this);
    list_->setObjectName(QStringLiteral("stylesList"));
    list_->setSelectionMode(QAbstractItemView::SingleSelection);
    list_->setDragEnabled(false);
    list_->setMovement(QListView::Static);
    list_->setResizeMode(QListView::Adjust);
    list_->setUniformItemSizes(true);
    list_->setFrameShape(QFrame::NoFrame);
    // The list's default height hint would claim a larger share of the panel
    // column than the other tabs in its group, squeezing the panels below.
    list_->setSizePolicy(QSizePolicy::Preferred, QSizePolicy::Ignored);
    list_->viewport()->installEventFilter(this);
    root->addWidget(list_, 1);

    auto* footer = new QWidget(this);
    footer->setObjectName(QStringLiteral("panelFooter"));
    auto* footerLayout = new QHBoxLayout(footer);
    footerLayout->setContentsMargins(4, 2, 4, 2);
    footerLayout->setSpacing(2);
    footerLayout->addStretch(1);
    const auto makeButton = [&](const QString& glyph, const QString& tip, const QString& name) {
        auto* button = new QToolButton(footer);
        button->setObjectName(name);
        button->setText(glyph);
        button->setToolTip(tip);
        button->setAutoRaise(true);
        footerLayout->addWidget(button);
        return button;
    };
    clearButton_ = makeButton(QStringLiteral("⊘"), tr("Clear Style"), QStringLiteral("stylesClear"));
    newButton_ = makeButton(QStringLiteral("+"), tr("Create New Style"), QStringLiteral("stylesNew"));
    deleteButton_ = makeButton(QStringLiteral("−"), tr("Delete Style"), QStringLiteral("stylesDelete"));
    root->addWidget(footer);

    connect(clearButton_, &QToolButton::clicked, this, &StylesPanel::clearStyle);
    connect(newButton_, &QToolButton::clicked, this, &StylesPanel::createInteractive);
    connect(deleteButton_, &QToolButton::clicked, this, [this] { deleteRow(list_->currentRow()); });
    connect(list_, &QListWidget::itemDoubleClicked, this, [this] { renameInteractive(); });
    connect(list_, &QListWidget::currentRowChanged, this, [this] { updateButtons(); });
    updatePresentation();
    updateButtons();
}

void StylesPanel::attachPresetStore(PresetStore& store)
{
    presets_ = &store;
    connect(&store, &PresetStore::changed, this, [this](int type) {
        if (type == int(PresetType::Styles) && !updating_) {
            rebuild();
        }
    });
    rebuild();
}

void StylesPanel::setView(PictureView* view)
{
    view_ = view;
    refresh();
}

void StylesPanel::refreshContent()
{
    updateButtons();
}

const PresetRow* StylesPanel::rowAt(int row) const
{
    if (!presets_ || row < 0) {
        return nullptr;
    }
    const auto& rows = presets_->rows(PresetType::Styles);
    return row < rows.size() ? &rows.at(row) : nullptr;
}

QIcon StylesPanel::thumbnail(const PresetRow& row)
{
    if (const auto it = thumbnails_.constFind(row.id); it != thumbnails_.cend()) {
        return *it;
    }
    const auto rgba = style_preset_thumbnail(bytes(row.native), kThumbnailPixels);
    QIcon icon;
    if (rgba.size() == size_t(kThumbnailPixels * kThumbnailPixels * 4)) {
        const QImage image(rgba.data(), kThumbnailPixels, kThumbnailPixels, kThumbnailPixels * 4,
                           QImage::Format_RGBA8888);
        icon = QIcon(QPixmap::fromImage(image.copy()));
    }
    thumbnails_.insert(row.id, icon);
    return icon;
}

void StylesPanel::rebuild()
{
    const QScopedValueRollback guard(updating_, true);
    const int current = list_->currentRow();
    list_->clear();
    QHash<quint64, QIcon> kept;
    if (presets_) {
        for (const auto& row : presets_->rows(PresetType::Styles)) {
            auto* item = new QListWidgetItem(list_);
            item->setData(Qt::UserRole, row.id);
            item->setData(kNameRole, row.name);
            item->setToolTip(row.name);
            item->setIcon(thumbnail(row));
            kept.insert(row.id, thumbnails_.value(row.id));
        }
    }
    thumbnails_ = kept;
    list_->setCurrentRow(qMin(current, list_->count() - 1));
    updatePresentation();
    updateButtons();
}

void StylesPanel::updatePresentation()
{
    const bool grid = displayMode_ == DisplayMode::SmallThumbnail
        || displayMode_ == DisplayMode::LargeThumbnail;
    list_->setViewMode(grid ? QListView::IconMode : QListView::ListMode);
    list_->setWrapping(grid);
    list_->setFlow(grid ? QListView::LeftToRight : QListView::TopToBottom);
    list_->setSpacing(grid ? 2 : 0);
    int icon = 0;
    switch (displayMode_) {
    case DisplayMode::TextOnly: icon = 0; break;
    case DisplayMode::SmallThumbnail: icon = 32; break;
    case DisplayMode::LargeThumbnail: icon = 64; break;
    case DisplayMode::SmallList: icon = 16; break;
    case DisplayMode::LargeList: icon = 32; break;
    }
    list_->setIconSize(QSize(icon, icon));
    list_->setGridSize(grid ? QSize(icon + 6, icon + 6) : QSize());
    for (int i = 0; i < list_->count(); ++i) {
        QListWidgetItem* item = list_->item(i);
        item->setText(grid ? QString() : item->data(kNameRole).toString());
        if (displayMode_ == DisplayMode::TextOnly) {
            item->setIcon(QIcon());
        } else if (item->icon().isNull()) {
            if (const PresetRow* row = rowAt(i)) {
                item->setIcon(thumbnail(*row));
            }
        }
    }
}

void StylesPanel::setDisplayMode(DisplayMode mode)
{
    displayMode_ = mode;
    updatePresentation();
}

bool StylesPanel::canCreateStyle() const
{
    if (!view_ || !view_->has_document()) {
        return false;
    }
    const QString path = view_->active_layer_path();
    return !path.isEmpty() && style_preset_can_apply(*view_, path)
           && (layer_style_has(*view_, path) || layer_style_has_blending(*view_, path));
}

void StylesPanel::updateButtons()
{
    newButton_->setEnabled(presets_ && canCreateStyle());
    deleteButton_->setEnabled(rowAt(list_->currentRow()) != nullptr);
    clearButton_->setEnabled(view_ && view_->has_document());
}

void StylesPanel::applyRow(int row, bool append)
{
    const PresetRow* preset = rowAt(row);
    if (!preset || !view_ || !view_->has_document()) {
        return;
    }
    applyStylePreset(*view_, selected_layer_paths(*view_), preset->native, append);
    updateButtons();
}

QString StylesPanel::uniqueName(const QString& base) const
{
    QStringList names;
    if (presets_) {
        for (const auto& row : presets_->rows(PresetType::Styles)) {
            names.push_back(row.name);
        }
    }
    QString name = base;
    for (int n = 2; names.contains(name); ++n) {
        name = QStringLiteral("%1 %2").arg(base).arg(n);
    }
    return name;
}

bool StylesPanel::createStyle(const QString& name, bool includeEffects, bool includeBlending)
{
    if (!presets_ || name.trimmed().isEmpty() || !canCreateStyle()) {
        return false;
    }
    const auto native = layer_style_make_preset(*view_, view_->active_layer_path(), name.trimmed(),
                                                includeEffects, includeBlending);
    if (native.empty()) {
        return false;
    }
    PresetRow row;
    row.name = name.trimmed();
    row.native = QByteArray(reinterpret_cast<const char*>(native.data()), qsizetype(native.size()));
    QString error;
    if (!presets_->append(PresetType::Styles, {row}, &error)) {
        QMessageBox::warning(this, tr("New Style"), error);
        return false;
    }
    list_->setCurrentRow(list_->count() - 1);
    return true;
}

void StylesPanel::createInteractive()
{
    if (!canCreateStyle()) {
        return;
    }
    const QString path = view_->active_layer_path();
    NewStyleDialog dialog(uniqueName(tr("Style")), layer_style_has(*view_, path), this);
    if (dialog.exec() == QDialog::Accepted) {
        createStyle(dialog.name(), dialog.includeEffects(), dialog.includeBlending());
    }
}

void StylesPanel::clearStyle()
{
    if (view_ && view_->has_document()) {
        layer_style_clear(*view_, selected_layer_paths(*view_));
        updateButtons();
    }
}

void StylesPanel::renameCurrent(const QString& name)
{
    const PresetRow* current = rowAt(list_->currentRow());
    const QString trimmed = name.trimmed();
    if (!current || trimmed.isEmpty() || trimmed == current->name) {
        return;
    }
    // The native bytes keep the old name; saving a set writes each row's own
    // name in its place, so only the row's name changes.
    auto rows = presets_->rows(PresetType::Styles);
    PresetRow& row = rows[list_->currentRow()];
    row.name = trimmed;
    QString error;
    if (!presets_->replace(PresetType::Styles, std::move(rows), &error)) {
        QMessageBox::warning(this, tr("Rename Style"), error);
    }
}

void StylesPanel::renameInteractive()
{
    const PresetRow* current = rowAt(list_->currentRow());
    if (!current) {
        return;
    }
    bool ok = false;
    const QString name = QInputDialog::getText(this, tr("Style Name"), tr("Name:"), QLineEdit::Normal,
                                               current->name, &ok);
    if (ok) {
        renameCurrent(name);
    }
}

void StylesPanel::deleteRow(int row)
{
    if (!rowAt(row)) {
        return;
    }
    auto rows = presets_->rows(PresetType::Styles);
    rows.removeAt(row);
    QString error;
    if (!presets_->replace(PresetType::Styles, std::move(rows), &error)) {
        QMessageBox::warning(this, tr("Delete Style"), error);
    }
}

void StylesPanel::startDrag(int row)
{
    const PresetRow* preset = rowAt(row);
    if (!preset) {
        return;
    }
    auto* mime = new QMimeData();
    mime->setData(kStylePresetMimeType, preset->native);
    auto* drag = new QDrag(this);
    drag->setMimeData(mime);
    drag->exec(Qt::CopyAction, Qt::CopyAction);
}

bool StylesPanel::eventFilter(QObject* watched, QEvent* event)
{
    if (watched != list_->viewport()) {
        return QWidget::eventFilter(watched, event);
    }
    switch (event->type()) {
    case QEvent::MouseButtonPress: {
        auto* mouse = static_cast<QMouseEvent*>(event);
        if (mouse->button() == Qt::LeftButton) {
            pressPos_ = mouse->position().toPoint();
            pressModifiers_ = mouse->modifiers();
            pressRow_ = list_->row(list_->itemAt(pressPos_));
        }
        break;
    }
    case QEvent::MouseMove: {
        auto* mouse = static_cast<QMouseEvent*>(event);
        if (pressRow_ >= 0 && mouse->buttons().testFlag(Qt::LeftButton)
            && (mouse->position().toPoint() - pressPos_).manhattanLength()
                   >= QApplication::startDragDistance()) {
            const int row = pressRow_;
            pressRow_ = -1;
            startDrag(row);
            return true;
        }
        break;
    }
    case QEvent::MouseButtonRelease: {
        auto* mouse = static_cast<QMouseEvent*>(event);
        const int row = pressRow_;
        pressRow_ = -1;
        if (mouse->button() != Qt::LeftButton || row < 0
            || list_->row(list_->itemAt(mouse->position().toPoint())) != row) {
            break;
        }
        if (pressModifiers_.testFlag(Qt::AltModifier)) {
            // After the release, so the view is not mid-event when its row goes.
            QTimer::singleShot(0, this, [this, row] { deleteRow(row); });
            return true;
        }
        applyRow(row, pressModifiers_.testFlag(Qt::ShiftModifier));
        break;
    }
    default: break;
    }
    return QWidget::eventFilter(watched, event);
}

void StylesPanel::runPresetCommand(const QString& action)
{
    if (action == QStringLiteral("styles.new")) {
        createInteractive();
        return;
    }
    for (const auto mode : {DisplayMode::TextOnly, DisplayMode::SmallThumbnail,
                            DisplayMode::LargeThumbnail, DisplayMode::SmallList,
                            DisplayMode::LargeList}) {
        if (action == modeId(mode)) {
            setDisplayMode(mode);
            return;
        }
    }
    if (action.startsWith(QStringLiteral("styles.")) || action.startsWith(QStringLiteral("append:"))
        || action.startsWith(QStringLiteral("replace:"))) {
        // Start once the panel menu's popup loop has unwound (see
        // SwatchesPanel::runPresetCommand, #1784).
        QTimer::singleShot(0, this, [this, action] {
            openPresetManager(window(), PresetType::Styles, action);
        });
    }
}

void StylesPanel::updatePanelMenu(QMenu* menu)
{
    for (QAction* action : menu->findChildren<QAction*>()) {
        const QString id = action->data().toString();
        if (id == QStringLiteral("styles.new")) {
            action->setEnabled(canCreateStyle());
        } else if (id.startsWith(QStringLiteral("styles.display."))) {
            action->setCheckable(true);
            action->setChecked(id == modeId(displayMode_));
        }
    }
    for (QAction* action : menu->actions()) {
        if (action->property("stylesLibrary").toBool()) {
            menu->removeAction(action);
            action->deleteLater();
        }
    }
    for (const QString& file : discoveredPresetFiles(PresetType::Styles)) {
        QMenu* library = menu->addMenu(escapeMnemonics(QFileInfo(file).completeBaseName()));
        library->menuAction()->setProperty("stylesLibrary", true);
        library->addAction(tr("Append"), this,
                           [this, file] { runPresetCommand(QStringLiteral("append:") + file); });
        library->addAction(tr("Replace"), this,
                           [this, file] { runPresetCommand(QStringLiteral("replace:") + file); });
    }
}

} // namespace pictura

#include "moc_styles_panel.cpp"
