#include "accessibility.h"
#include <QtGui/QKeyEvent>
#include "options_bar.h"

#include "api/layers_bridge.h"
#include "icons.h"
#include "preset_manager.h"

#include <QtCore/QCoreApplication>
#include <QtCore/QSignalBlocker>
#include <QtGui/QActionGroup>
#include <QtGui/QIcon>
#include <QtGui/QMouseEvent>
#include <QtGui/QPixmap>
#include <QtGui/QScreen>
#include <QtWidgets/QApplication>
#include <QtWidgets/QGridLayout>
#include <QtWidgets/QInputDialog>
#include <QtWidgets/QLineEdit>
#include <QtWidgets/QListWidget>
#include <QtWidgets/QMenu>
#include <QtWidgets/QMessageBox>
#include <QtWidgets/QScrollArea>
#include <QtWidgets/QStyleOption>
#include <QtWidgets/QStylePainter>
#include <QtWidgets/QToolButton>
#include <QtWidgets/QVBoxLayout>
#include <QtWidgets/QWidgetAction>

#include <algorithm>
#include <array>

namespace pictura {
namespace {

constexpr auto shapeType = PresetType::CustomShapes;
constexpr int previewRole = Qt::UserRole + 1;

QString pickerText(const char* label)
{
    return QCoreApplication::translate("PicturaUi", label);
}

int builtinIndex(const PresetRow& row)
{
    return row.values.value(QStringLiteral("index")).toInt(-1);
}

QIcon shapeIcon(const PresetRow& row)
{
    const int index = builtinIndex(row);
    return QIcon(QPixmap::fromImage(index >= 0 ? shape_custom_preview(index, 64) : row.preview));
}

bool isActiveShape(const PresetRow& row, const ShapeOptions& options)
{
    const int index = builtinIndex(row);
    return index >= 0 ? options.customPreset.isEmpty() && options.custom == index
                      : options.customPreset == row.native;
}

enum class ShapeView { Text, SmallThumbnails, LargeThumbnails, SmallList, LargeList };

class ShapeList final : public QListWidget {
public:
    explicit ShapeList(QWidget* parent) : QListWidget(parent)
    {
        setFrameShape(QFrame::NoFrame);
        setSelectionMode(QAbstractItemView::ExtendedSelection);
        setVerticalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
        setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
        setMovement(QListView::Static);
        setResizeMode(QListView::Adjust);
        setUniformItemSizes(true);
        setSizePolicy(QSizePolicy::Ignored, QSizePolicy::Fixed);
    }

    void present(ShapeView mode)
    {
        thumbnails_ = mode == ShapeView::SmallThumbnails || mode == ShapeView::LargeThumbnails;
        const bool large = mode == ShapeView::LargeThumbnails || mode == ShapeView::LargeList;
        const int edge = large ? 48 : 26;
        const bool textOnly = mode == ShapeView::Text;
        rowHeight_ = textOnly ? fontMetrics().height() + 8 : edge + 10;
        setViewMode(thumbnails_ ? QListView::IconMode : QListView::ListMode);
        setFlow(thumbnails_ ? QListView::LeftToRight : QListView::TopToBottom);
        setWrapping(thumbnails_);
        setGridSize(thumbnails_ ? QSize(rowHeight_, rowHeight_) : QSize());
        setIconSize(textOnly ? QSize(0, 0) : QSize(edge, edge));
        for (int i = 0; i < count(); ++i) {
            auto* entry = item(i);
            entry->setText(thumbnails_ ? QString() : entry->toolTip());
            entry->setIcon(textOnly ? QIcon() : entry->data(previewRole).value<QIcon>());
            entry->setSizeHint(QSize(thumbnails_ ? rowHeight_ : 0, rowHeight_));
        }
        fitRows();
    }

protected:
    void resizeEvent(QResizeEvent* event) override
    {
        QListWidget::resizeEvent(event);
        fitRows();
    }

private:
    void fitRows()
    {
        const int columns = thumbnails_ ? qMax(1, viewport()->width() / rowHeight_) : 1;
        const int height = ((count() + columns - 1) / columns) * rowHeight_;
        if (minimumHeight() != height) setFixedHeight(height);
    }

    bool thumbnails_ = false;
    int rowHeight_ = 24;
};

class PickerGrip final : public QWidget {
public:
    PickerGrip(QWidget* panel, QMenu* menu) : QWidget(panel), panel_(panel), menu_(menu)
    {
        setFocusPolicy(Qt::TabFocus);
        accessibility::setPaintedRole(this, QAccessible::Grip);
        setAccessibleName(tr("Resize shape picker"));
        setObjectName(QStringLiteral("optionsShapeCustomResize"));
        setFixedSize(18, 18);
        setCursor(Qt::SizeFDiagCursor);
        setToolTip(pickerText(QT_TRANSLATE_NOOP("PicturaUi", "Resize shape picker")));
    }

protected:
    void keyPressEvent(QKeyEvent* event) override
    {
        if (!accessibility::resizeGrip(this, event))
            QWidget::keyPressEvent(event);
    }

    void paintEvent(QPaintEvent*) override
    {
        QStyleOptionSizeGrip option;
        option.initFrom(this);
        option.corner = Qt::BottomRightCorner;
        QStylePainter painter(this);
        painter.drawControl(QStyle::CE_SizeGrip, option);
    }

    void mousePressEvent(QMouseEvent* event) override
    {
        if (event->button() != Qt::LeftButton) return;
        origin_ = event->globalPosition().toPoint();
        initialSize_ = menu_->size();
        initialPosition_ = menu_->pos();
        menuMargins_ = initialSize_ - panel_->size();
        dragging_ = true;
        event->accept();
    }

    void mouseMoveEvent(QMouseEvent* event) override
    {
        if (!dragging_) return;
        const QPoint delta = event->globalPosition().toPoint() - origin_;
        const QRect available = menu_->screen()->availableGeometry();
        const QSize minimum = (QSize(258, 172) + menuMargins_).boundedTo(available.size());
        const QSize size = (initialSize_ + QSize(delta.x(), delta.y()))
            .boundedTo(available.size()).expandedTo(minimum);
        const QPoint position(std::clamp(initialPosition_.x(), available.left(),
                                         available.right() - size.width() + 1),
                              std::clamp(initialPosition_.y(), available.top(),
                                         available.bottom() - size.height() + 1));

        panel_->setFixedSize(size - menuMargins_);
        menu_->setFixedSize(size);
        if (position != menu_->pos()) menu_->move(position);
        event->accept();
    }

    void mouseReleaseEvent(QMouseEvent* event) override
    {
        if (event->button() != Qt::LeftButton) return;
        dragging_ = false;
        event->accept();
    }

private:
    QWidget* panel_;
    QMenu* menu_;
    QPoint origin_;
    QPoint initialPosition_;
    QSize initialSize_;
    QSize menuMargins_;
    bool dragging_ = false;
};

struct ShapeSection {
    QToolButton* header;
    ShapeList* list;
};

class ShapePickerPanel final : public QWidget {
public:
    ShapePickerPanel(QToolButton* button, QMenu* menu, std::function<void(const PresetRow*)> choose)
        : QWidget(menu), button_(button), menu_(menu), choose_(std::move(choose))
    {
        setObjectName(QStringLiteral("optionsShapeCustomPanel"));
        setFixedSize(362, 256);
        auto* layout = new QGridLayout(this);
        layout->setContentsMargins(8, 8, 8, 5);
        layout->setSpacing(6);
        layout->setRowStretch(0, 1);
        layout->setColumnStretch(0, 1);

        auto* scroll = new QScrollArea(this);
        scroll->setWidgetResizable(true);
        scroll->setVerticalScrollBarPolicy(Qt::ScrollBarAlwaysOn);
        scroll->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
        auto* content = new QWidget(scroll);
        auto* groups = new QVBoxLayout(content);
        groups->setContentsMargins(5, 5, 5, 5);
        groups->setSpacing(4);
        sections_ = {{
            addSection(groups, content, pickerText(QT_TRANSLATE_NOOP("PicturaUi", "Built-in Shapes")), "Defaults", "DefaultGrid"),
            addSection(groups, content, pickerText(QT_TRANSLATE_NOOP("PicturaUi", "Custom Shapes")), "Custom", "Grid"),
        }};
        groups->addStretch();
        scroll->setWidget(content);
        layout->addWidget(scroll, 0, 0);
        layout->addWidget(buildGear(), 0, 1, Qt::AlignTop);
        layout->addWidget(new PickerGrip(this, menu), 1, 0, 1, 2, Qt::AlignRight | Qt::AlignAbsolute);

        for (const auto& section : sections_) {
            auto* list = section.list;
            connect(list, &QListWidget::itemSelectionChanged, this, [this, list] {
                const auto picked = list->selectedItems();
                if (!picked.isEmpty()) {
                    auto* current = list->currentItem();
                    if (!current || !current->isSelected()) current = picked.first();
                    activate(current);
                }
                syncActions();
            });
            connect(list, &QListWidget::itemClicked, this, [this, list](QListWidgetItem* entry) {
                if (entry->isSelected()) activate(entry);
                if (!(QApplication::keyboardModifiers() & (Qt::ControlModifier | Qt::ShiftModifier))) {
                    for (const auto& other : sections_) {
                        if (other.list != list) {
                            const QSignalBlocker block(other.list);
                            other.list->clearSelection();
                        }
                    }
                }
                syncActions();
            });
            connect(list, &QListWidget::itemActivated, menu, &QMenu::close);
        }
    }

    void rebuild(const ShapeOptions& options)
    {
        const auto selected = selection();
        for (const auto& section : sections_) {
            const QSignalBlocker block(section.list);
            section.list->clear();
        }
        for (const auto& row : rows()) {
            auto* list = sections_[builtinIndex(row) >= 0 ? 0 : 1].list;
            const QSignalBlocker block(list);
            auto* entry = new QListWidgetItem(list);
            entry->setToolTip(row.name);
            entry->setData(Qt::AccessibleTextRole, row.name);
            entry->setData(Qt::UserRole, row.id);
            entry->setData(previewRole, shapeIcon(row));
            entry->setSelected(selected.contains(row.id));
        }
        for (const auto& section : sections_) {
            section.header->setVisible(section.list->count() > 0);
            section.list->setVisible(section.list->count() > 0 && section.header->isChecked());
            section.list->present(mode_);
        }
        const auto* row = rowForId(activeId_);
        if (!row) row = rowForOptions(options);
        if (!row && !rows().isEmpty()) row = &rows().front();
        presentActive(row, true);
        if (row && selection().isEmpty()) selectOnly(row->id);
        syncActions();
        choose_(row);
    }

    void sync(const ShapeOptions& options)
    {
        const auto* row = rowForOptions(options);
        const quint64 id = row ? row->id : 0;
        if (activeId_ != id) selectOnly(id);
        presentActive(row);
        syncActions();
    }

private:
    static quint64 entryId(const QListWidgetItem* entry)
    {
        return entry->data(Qt::UserRole).toULongLong();
    }

    static ShapeSection addSection(QVBoxLayout* groups, QWidget* parent, const QString& title,
                                   const char* headerName, const char* listName)
    {
        auto* header = new QToolButton(parent);
        header->setObjectName(QStringLiteral("optionsShapeCustom") + QString::fromLatin1(headerName));
        header->setText(title);
        header->setToolButtonStyle(Qt::ToolButtonTextBesideIcon);
        header->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Fixed);
        header->setCheckable(true);
        header->setChecked(true);
        header->setArrowType(Qt::DownArrow);
        auto* list = new ShapeList(parent);
        list->setObjectName(QStringLiteral("optionsShapeCustom") + QString::fromLatin1(listName));
        list->setAccessibleName(title);
        groups->addWidget(header);
        groups->addWidget(list);
        QObject::connect(header, &QToolButton::toggled, list, [header, list](bool expanded) {
            const auto closedArrow = header->layoutDirection() == Qt::RightToLeft
                ? Qt::LeftArrow : Qt::RightArrow;
            header->setArrowType(expanded ? Qt::DownArrow : closedArrow);
            list->setVisible(expanded);
        });
        return {header, list};
    }

    QToolButton* buildGear()
    {
        auto* gear = new QToolButton(this);
        gear->setObjectName(QStringLiteral("optionsShapeCustomGear"));
        gear->setIcon(icon(QStringLiteral("view.options")));
        gear->setToolTip(pickerText(QT_TRANSLATE_NOOP("PicturaUi", "Shape picker options")));
        gear->setPopupMode(QToolButton::InstantPopup);
        auto* settings = new QMenu(gear);
        gear->setMenu(settings);
        const auto action = [settings](const char* title, const char* name) {
            auto* item = settings->addAction(pickerText(title));
            item->setObjectName(QStringLiteral("optionsShapeCustom") + QString::fromLatin1(name));
            return item;
        };
        rename_ = action(QT_TRANSLATE_NOOP("PicturaUi", "Rename Shape..."), "Rename");
        remove_ = action(QT_TRANSLATE_NOOP("PicturaUi", "Delete Shape..."), "Delete");
        connect(rename_, &QAction::triggered, this, [this] { rename(); });
        connect(remove_, &QAction::triggered, this, [this] { remove(); });
        settings->addSeparator();
        auto* display = new QActionGroup(settings);
        const auto presentation = [this, display, action](const char* title, const char* name, ShapeView mode) {
            auto* item = action(title, name);
            item->setCheckable(true);
            display->addAction(item);
            item->setChecked(mode == mode_);
            connect(item, &QAction::triggered, this, [this, mode] {
                mode_ = mode;
                for (const auto& section : sections_) section.list->present(mode_);
            });
        };
        presentation(QT_TRANSLATE_NOOP("PicturaUi", "Text Only"), "Text", ShapeView::Text);
        presentation(QT_TRANSLATE_NOOP("PicturaUi", "Small Thumbnail"), "SmallThumbnail", ShapeView::SmallThumbnails);
        presentation(QT_TRANSLATE_NOOP("PicturaUi", "Large Thumbnail"), "LargeThumbnail", ShapeView::LargeThumbnails);
        presentation(QT_TRANSLATE_NOOP("PicturaUi", "Small List"), "SmallList", ShapeView::SmallList);
        presentation(QT_TRANSLATE_NOOP("PicturaUi", "Large List"), "LargeList", ShapeView::LargeList);
        settings->addSeparator();
        auto* append = action(QT_TRANSLATE_NOOP("PicturaUi", "Append Default Shapes"), "Append");
        connect(append, &QAction::triggered, this, [this] {
            QString error;
            if (!store_.reset(shapeType, true, &error)) warn(error);
        });
        auto* load = action(QT_TRANSLATE_NOOP("PicturaUi", "Import Shapes..."), "Load");
        auto* replace = action(QT_TRANSLATE_NOOP("PicturaUi", "Replace Shapes..."), "Replace");
        const auto import = [this](bool replace) {
            menu_->close();
            pickCustomShapeLibrary(button_->window(), replace);
        };
        connect(load, &QAction::triggered, this, [import] { import(false); });
        connect(replace, &QAction::triggered, this, [import] { import(true); });
        export_ = action(QT_TRANSLATE_NOOP("PicturaUi", "Export Selected Shapes..."), "Export");
        connect(export_, &QAction::triggered, this, [this] {
            auto selected = rows();
            const auto ids = selection();
            selected.removeIf([&ids](const PresetRow& row) { return !ids.contains(row.id); });
            menu_->close();
            if (!selected.isEmpty()) saveCustomShapeLibrary(button_->window(), std::move(selected));
        });
        auto* save = action(QT_TRANSLATE_NOOP("PicturaUi", "Save Shapes..."), "Save");
        connect(save, &QAction::triggered, this, [this] {
            menu_->close();
            saveCustomShapeLibrary(button_->window(), rows());
        });
        auto* reset = action(QT_TRANSLATE_NOOP("PicturaUi", "Reset Shapes..."), "Reset");
        connect(reset, &QAction::triggered, this, [this] {
            menu_->close();
            const QString title = pickerText(QT_TRANSLATE_NOOP("PicturaUi", "Reset Shapes"));
            if (QMessageBox::question(button_->window(), title,
                    pickerText(QT_TRANSLATE_NOOP("PicturaUi", "Restore the default shapes?"))) != QMessageBox::Yes) return;
            QString error;
            if (!store_.reset(shapeType, false, &error)) {
                QMessageBox::warning(button_->window(), title, error);
                return;
            }
            if (!rows().isEmpty()) {
                const auto* first = &rows().front();
                selectOnly(first->id);
                presentActive(first);
                syncActions();
                choose_(first);
            }
        });
        auto* manager = action(QT_TRANSLATE_NOOP("PicturaUi", "Preset Manager..."), "Manager");
        connect(manager, &QAction::triggered, this, [this] {
            menu_->close();
            openPresetManager(button_->window(), shapeType);
        });
        return gear;
    }

    const PresetRows& rows() const { return store_.rows(shapeType); }

    const PresetRow* rowForId(quint64 id) const
    {
        const auto found = std::find_if(rows().cbegin(), rows().cend(),
                                       [id](const PresetRow& row) { return row.id == id; });
        return found == rows().cend() ? nullptr : &*found;
    }

    const PresetRow* rowForOptions(const ShapeOptions& options) const
    {
        if (const auto* row = rowForId(activeId_); row && isActiveShape(*row, options)) return row;
        const auto found = std::find_if(rows().cbegin(), rows().cend(),
            [&options](const PresetRow& row) { return isActiveShape(row, options); });
        return found == rows().cend() ? nullptr : &*found;
    }

    void activate(QListWidgetItem* entry)
    {
        const auto id = entryId(entry);
        if (const auto* row = rowForId(id); row && id != activeId_) {
            presentActive(row);
            choose_(row);
        }
    }

    void presentActive(const PresetRow* row, bool refreshIcon = false)
    {
        const quint64 id = row ? row->id : 0;
        if (refreshIcon || id != activeId_) button_->setIcon(row ? shapeIcon(*row) : QIcon());
        activeId_ = id;
        button_->setAccessibleName(row ? row->name : pickerText(QT_TRANSLATE_NOOP("PicturaUi", "Custom Shape picker")));
    }

    void selectOnly(quint64 id)
    {
        for (const auto& section : sections_) {
            auto* list = section.list;
            const QSignalBlocker block(list);
            list->clearSelection();
            list->setCurrentRow(-1);
            for (int i = 0; i < list->count(); ++i) {
                if (entryId(list->item(i)) == id) {
                    list->setCurrentRow(i);
                    break;
                }
            }
        }
    }

    QSet<quint64> selection() const
    {
        QSet<quint64> selected;
        for (const auto& section : sections_) {
            for (auto* entry : section.list->selectedItems()) selected.insert(entryId(entry));
        }
        return selected;
    }

    void syncActions()
    {
        const auto count = selection().size();
        rename_->setEnabled(count == 1);
        remove_->setEnabled(count > 0);
        export_->setEnabled(count > 0);
    }

    void rename()
    {
        const auto ids = selection();
        if (ids.size() != 1) return;
        const quint64 id = *ids.begin();
        const auto* row = rowForId(id);
        if (!row) return;
        const QString oldName = row->name;
        menu_->close();
        bool accepted = false;
        const QString name = QInputDialog::getText(button_->window(),
            pickerText(QT_TRANSLATE_NOOP("PicturaUi", "Rename Shape")),
            pickerText(QT_TRANSLATE_NOOP("PicturaUi", "Name")), QLineEdit::Normal, oldName, &accepted).trimmed();
        if (!accepted || name.isEmpty()) return;
        auto updated = rows();
        auto found = std::find_if(updated.begin(), updated.end(),
                                  [id](const PresetRow& entry) { return entry.id == id; });
        if (found == updated.end() || found->name == name) return;
        found->name = name;
        QString error;
        if (!store_.replace(shapeType, std::move(updated), &error)) warn(error);
    }

    void remove()
    {
        const auto ids = selection();
        if (ids.isEmpty()) return;
        menu_->close();
        if (QMessageBox::question(button_->window(),
                pickerText(QT_TRANSLATE_NOOP("PicturaUi", "Delete Shape")),
                pickerText(QT_TRANSLATE_NOOP("PicturaUi", "Delete the selected shapes?"))) != QMessageBox::Yes) return;
        auto updated = rows();
        if (updated.removeIf([&ids](const PresetRow& row) { return ids.contains(row.id); }) == 0) return;
        QString error;
        if (!store_.replace(shapeType, std::move(updated), &error)) warn(error);
    }

    void warn(const QString& error) const
    {
        QMessageBox::warning(button_->window(), pickerText(QT_TRANSLATE_NOOP("PicturaUi", "Custom Shapes")), error);
    }

    QToolButton* button_;
    QMenu* menu_;
    std::function<void(const PresetRow*)> choose_;
    PresetStore& store_ = PresetStore::current();
    std::array<ShapeSection, 2> sections_{};
    ShapeView mode_ = ShapeView::SmallThumbnails;
    quint64 activeId_ = 0;
    QAction* rename_ = nullptr;
    QAction* remove_ = nullptr;
    QAction* export_ = nullptr;
};

} // namespace

QToolButton* OptionsBar::buildShapePicker(QWidget* page, const ShapeUpdate& update, ShapeSyncs& syncs)
{
    auto* button = new QToolButton(page);
    button->setObjectName(QStringLiteral("optionsShapeCustom"));
    button->setToolTip(pickerText(QT_TRANSLATE_NOOP("PicturaUi", "Click to open Custom Shape picker")));
    button->setIconSize(QSize(24, 24));
    button->setPopupMode(QToolButton::InstantPopup);
    auto* menu = new QMenu(button);
    auto* panel = new ShapePickerPanel(button, menu, [update](const PresetRow* row) {
        const int index = row ? qMax(0, builtinIndex(*row)) : -1;
        const QByteArray preset = row && builtinIndex(*row) < 0 ? row->native : QByteArray();
        update([index, preset](ShapeOptions& options) {
            options.custom = index;
            options.customPreset = preset;
            if (options.geometry == 4 && !hasCustomShapeSize(preset)) options.geometry = 0;
        });
    });
    auto* action = new QWidgetAction(menu);
    action->setDefaultWidget(panel);
    menu->addAction(action);
    button->setMenu(menu);
    const auto rebuild = [this, panel] {
        if (shape_) panel->rebuild(shape_->get());
    };
    rebuild();
    connect(&PresetStore::current(), &PresetStore::changed, panel, [rebuild](int type) {
        if (type == int(shapeType)) rebuild();
    });
    syncs.push_back([panel](const ShapeOptions& options) { panel->sync(options); });
    return button;
}

} // namespace pictura
