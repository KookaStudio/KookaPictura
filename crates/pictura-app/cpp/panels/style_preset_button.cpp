#include "style_preset_button.h"

#include "api/layers_bridge.h"
#include "preset_store.h"

#include <QtCore/QCoreApplication>
#include <QtCore/QHash>
#include <QtCore/QSignalBlocker>
#include <QtGui/QColor>
#include <QtGui/QIcon>
#include <QtGui/QImage>
#include <QtGui/QPainter>
#include <QtGui/QPalette>
#include <QtGui/QPen>
#include <QtGui/QPixmap>
#include <QtWidgets/QApplication>
#include <QtWidgets/QGridLayout>
#include <QtWidgets/QListWidget>
#include <QtWidgets/QMenu>
#include <QtWidgets/QWidgetAction>

#include <cstdint>
#include <utility>

namespace pictura {

namespace {

constexpr int kThumbnailPixels = 48;

::rust::Slice<const std::uint8_t> bytes(const QByteArray& data)
{
    return {reinterpret_cast<const std::uint8_t*>(data.constData()), size_t(data.size())};
}

QIcon noStyleIcon()
{
    static const QIcon icon = [] {
        QPixmap pixmap(kThumbnailPixels, kThumbnailPixels);
        pixmap.fill(Qt::white);
        QPainter painter(&pixmap);
        painter.setRenderHint(QPainter::Antialiasing, true);
        painter.setPen(QPen(QColor(0xd0, 0x20, 0x20), 3));
        painter.drawLine(6, kThumbnailPixels - 6, kThumbnailPixels - 6, 6);
        painter.setPen(QApplication::palette().color(QPalette::Mid));
        painter.drawRect(0, 0, kThumbnailPixels - 1, kThumbnailPixels - 1);
        return QIcon(pixmap);
    }();
    return icon;
}

QIcon styleIcon(const QByteArray& native)
{
    static QHash<QByteArray, QIcon> cache;
    if (const auto it = cache.constFind(native); it != cache.cend()) {
        return *it;
    }
    const auto rgba = style_preset_thumbnail(bytes(native), kThumbnailPixels);
    QIcon icon;
    if (rgba.size() == size_t(kThumbnailPixels * kThumbnailPixels * 4)) {
        const QImage image(rgba.data(), kThumbnailPixels, kThumbnailPixels, kThumbnailPixels * 4,
                           QImage::Format_RGBA8888);
        icon = QIcon(QPixmap::fromImage(image.copy()));
    }
    cache.insert(native, icon);
    return icon;
}

} // namespace

StylePresetButton::StylePresetButton(const QString& objectName, const QByteArray& current,
                                     std::function<void(const QByteArray&)> choose,
                                     QWidget* parent)
    : QToolButton(parent)
    , style_(current)
    , choose_(std::move(choose))
{
    setObjectName(objectName);
    setIconSize(QSize(24, 24));
    setPopupMode(QToolButton::InstantPopup);
    setToolTip(QCoreApplication::translate("PicturaUi", "Select a style before drawing"));

    menu_ = new QMenu(this);
    auto* panel = new QWidget(menu_);
    auto* grid = new QGridLayout(panel);
    list_ = new QListWidget(panel);
    list_->setObjectName(objectName + QStringLiteral("Grid"));
    list_->setViewMode(QListView::IconMode);
    list_->setIconSize(QSize(kThumbnailPixels, kThumbnailPixels));
    list_->setGridSize(QSize(kThumbnailPixels + 8, kThumbnailPixels + 8));
    list_->setResizeMode(QListView::Adjust);
    list_->setMovement(QListView::Static);
    list_->setMinimumSize(280, 160);
    grid->addWidget(list_, 0, 0);
    auto* action = new QWidgetAction(menu_);
    action->setDefaultWidget(panel);
    menu_->addAction(action);
    setMenu(menu_);

    connect(list_, &QListWidget::currentRowChanged, this, [this](int row) {
        if (!rebuilding_) {
            applyRow(row);
        }
    });
    connect(list_, &QListWidget::itemClicked, this,
            [this](QListWidgetItem* item) { applyRow(list_->row(item)); });

    rebuild();
    syncSelection();
    updateIcon();

    connect(&PresetStore::current(), &PresetStore::changed, this, [this](int type) {
        if (type == int(PresetType::Styles)) {
            rebuild();
            syncSelection();
            updateIcon();
        }
    });
}

void StylePresetButton::rebuild()
{
    rebuilding_ = true;
    const QSignalBlocker block(list_);
    list_->clear();
    auto* none = new QListWidgetItem(noStyleIcon(),
                                     QCoreApplication::translate("PicturaUi", "No Style"), list_);
    none->setData(Qt::UserRole, QByteArray());
    none->setToolTip(QCoreApplication::translate("PicturaUi", "No Style"));
    for (const auto& row : PresetStore::current().rows(PresetType::Styles)) {
        auto* item = new QListWidgetItem(styleIcon(row.native), row.name, list_);
        item->setData(Qt::UserRole, row.native);
        item->setToolTip(row.name);
    }
    rebuilding_ = false;
}

void StylePresetButton::syncSelection()
{
    const QSignalBlocker block(list_);
    int selected = style_.isEmpty() ? 0 : -1;
    if (!style_.isEmpty()) {
        for (int row = 1; row < list_->count(); ++row) {
            if (list_->item(row)->data(Qt::UserRole).toByteArray() == style_) {
                selected = row;
                break;
            }
        }
    }
    list_->setCurrentRow(selected);
}

void StylePresetButton::updateIcon()
{
    if (style_.isEmpty()) {
        setIcon(noStyleIcon());
        setToolTip(QCoreApplication::translate("PicturaUi", "Style: No Style"));
        return;
    }
    for (int row = 1; row < list_->count(); ++row) {
        const QListWidgetItem* item = list_->item(row);
        if (item->data(Qt::UserRole).toByteArray() == style_) {
            setIcon(item->icon());
            setToolTip(QCoreApplication::translate("PicturaUi", "Style: %1").arg(item->toolTip()));
            return;
        }
    }
    setIcon(styleIcon(style_));
    setToolTip(QCoreApplication::translate("PicturaUi", "Style"));
}

void StylePresetButton::setStyle(const QByteArray& native)
{
    if (style_ == native) {
        return;
    }
    style_ = native;
    syncSelection();
    updateIcon();
}

void StylePresetButton::applyRow(int row)
{
    if (row < 0 || row >= list_->count()) {
        return;
    }
    const QByteArray native = list_->item(row)->data(Qt::UserRole).toByteArray();
    const bool changed = native != style_;
    style_ = native;
    updateIcon();
    if (menu_) {
        menu_->close();
    }
    if (changed && choose_) {
        choose_(native);
    }
}

} // namespace pictura
