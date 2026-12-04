#include "menus_tab.h"

#include "commands.h"
#include "panels/panel_group.h"
#include "shortcut_sets.h"

#include <QtCore/QCoreApplication>
#include <QtCore/QSignalBlocker>
#include <QtWidgets/QComboBox>
#include <QtWidgets/QHBoxLayout>
#include <QtWidgets/QHeaderView>
#include <QtWidgets/QInputDialog>
#include <QtWidgets/QLabel>
#include <QtWidgets/QLineEdit>
#include <QtWidgets/QMessageBox>
#include <QtWidgets/QPushButton>
#include <QtWidgets/QTreeWidget>
#include <QtWidgets/QTreeWidgetItemIterator>
#include <QtWidgets/QVBoxLayout>

namespace pictura {

namespace {

constexpr int kKeyRole = Qt::UserRole + 1;
constexpr int kLabelColumn = 0;
constexpr int kVisibilityColumn = 1;
constexpr int kColourColumn = 2;

// "toolPresetsPanel" -> "Tool Presets".
QString panelTitle(const QString& objectName)
{
    QString base = objectName;
    if (base.endsWith(QLatin1String("Panel"))) {
        base.chop(5);
    }
    QString title;
    for (int i = 0; i < base.size(); ++i) {
        const QChar c = base.at(i);
        if (i == 0) {
            title += c.toUpper();
        } else {
            if (c.isUpper()) {
                title += QLatin1Char(' ');
            }
            title += c;
        }
    }
    return title;
}

QString colourLabel(const QString& id)
{
    for (const MenuColour& colour : menuColours()) {
        if (id == QLatin1String(colour.id)) {
            return QCoreApplication::translate("pictura::MenuSets", colour.label);
        }
    }
    return MenusTab::tr("None");
}

QString uiText(const QString& label)
{
    return QCoreApplication::translate("PicturaUi", label.toUtf8().constData());
}

} // namespace

MenusTab::MenusTab(CommandRegistry* registry, QWidget* parent)
    : QWidget(parent), registry_(registry)
{
    setObjectName(QStringLiteral("menusTab"));
    auto* column = new QVBoxLayout(this);
    auto* top = new QHBoxLayout;
    top->addWidget(new QLabel(tr("Menu For:"), this));
    scopeCombo_ = new QComboBox(this);
    scopeCombo_->setObjectName(QStringLiteral("menusScope"));
    scopeCombo_->addItem(tr("Application Menus"));
    scopeCombo_->addItem(tr("Panel Menus"));
    connect(scopeCombo_, &QComboBox::currentIndexChanged, this, [this](int index) {
        scope_ = index == 1 ? Scope::PanelMenus : Scope::ApplicationMenus;
        buildRows();
    });
    top->addWidget(scopeCombo_);
    top->addStretch(1);
    top->addWidget(new QLabel(tr("Set:"), this));
    setCombo_ = new QComboBox(this);
    setCombo_->setObjectName(QStringLiteral("menusSet"));
    connect(setCombo_, &QComboBox::currentIndexChanged, this, &MenusTab::chooseSet);
    top->addWidget(setCombo_);
    auto* saveButton = new QPushButton(tr("Save Set"), this);
    saveButton->setObjectName(QStringLiteral("menusSaveSet"));
    connect(saveButton, &QPushButton::clicked, this, [this] { saveSet(); });
    auto* saveAsButton = new QPushButton(tr("Save Set As…"), this);
    saveAsButton->setObjectName(QStringLiteral("menusSaveSetAs"));
    connect(saveAsButton, &QPushButton::clicked, this, [this] { saveSetAs(); });
    deleteSetButton_ = new QPushButton(tr("Delete Set"), this);
    deleteSetButton_->setObjectName(QStringLiteral("menusDeleteSet"));
    connect(deleteSetButton_, &QPushButton::clicked, this, &MenusTab::deleteSet);
    for (QPushButton* button : {saveButton, saveAsButton, deleteSetButton_}) {
        button->setAutoDefault(false);
        top->addWidget(button);
    }
    column->addLayout(top);

    tree_ = new QTreeWidget(this);
    tree_->setObjectName(QStringLiteral("menusTree"));
    tree_->setColumnCount(3);
    tree_->header()->setSectionResizeMode(kLabelColumn, QHeaderView::Stretch);
    connect(tree_, &QTreeWidget::itemChanged, this, [this](QTreeWidgetItem* item, int column) {
        const QString key = item->data(kLabelColumn, kKeyRole).toString();
        if (column != kVisibilityColumn || key.isEmpty()) {
            return;
        }
        MenuItemState state = working_.value(key);
        state.visible = item->checkState(kVisibilityColumn) == Qt::Checked;
        setItemState(key, state);
    });
    connect(tree_, &QTreeWidget::currentItemChanged, this,
            [this](QTreeWidgetItem* current, QTreeWidgetItem* previous) {
                if (previous && colourEditor_) {
                    tree_->removeItemWidget(previous, kColourColumn);
                    colourEditor_ = nullptr;
                }
                editColourOf(current);
            });
    column->addWidget(tree_, 1);
    notice_ = new QLabel(this);
    notice_->setObjectName(QStringLiteral("menusNotice"));
    notice_->setWordWrap(true);
    column->addWidget(notice_);

    populateSetCombo();
    buildRows();
}

void MenusTab::setState(const QString& activeSet, const MenuItems& items)
{
    activeSet_ = menuSetExists(activeSet) ? activeSet : QString();
    baseline_ = setItems(activeSet_);
    working_.clear();
    for (auto it = items.cbegin(); it != items.cend(); ++it) {
        if (!it.value().isDefault()) {
            working_.insert(it.key(), it.value());
        }
    }
    populateSetCombo();
    buildRows();
}

void MenusTab::buildRows()
{
    const QSignalBlocker blocker(tree_);
    colourEditor_ = nullptr;
    tree_->clear();
    QHash<QString, QTreeWidgetItem*> groups;
    if (scope_ == Scope::ApplicationMenus) {
        tree_->setHeaderLabels({tr("Application Menu Command"), tr("Visibility"), tr("Color")});
        for (const CommandInfo& info : registry_->describe()) {
            if (info.path.isEmpty()) {
                continue;
            }
            addRow(groupItem(groups, info.path.mid(0, info.path.size() - 1)), info.label,
                   appMenuKey(info.id));
        }
    } else {
        tree_->setHeaderLabels({tr("Panel Menu Command"), tr("Visibility"), tr("Color")});
        for (const PanelMenuEntry& entry : panelMenuEntries()) {
            QStringList path{panelTitle(entry.panel)};
            if (entry.labels.size() > 1) {
                path << uiText(entry.labels.first());
            }
            addRow(groupItem(groups, path), uiText(entry.labels.last()),
                   panelMenuKey(entry.panel, entry.labels));
        }
    }
}

QTreeWidgetItem* MenusTab::groupItem(QHash<QString, QTreeWidgetItem*>& groups,
                                     const QStringList& path)
{
    QTreeWidgetItem* parent = nullptr;
    QString id;
    for (const QString& part : path) {
        id += part + QChar(u'\x1f');
        QTreeWidgetItem* group = groups.value(id);
        if (!group) {
            const QString text = commandDisplayText(part);
            group = parent ? new QTreeWidgetItem(parent, {text}) : new QTreeWidgetItem(tree_, {text});
            group->setFlags(Qt::ItemIsEnabled);
            groups.insert(id, group);
        }
        parent = group;
    }
    return parent;
}

void MenusTab::addRow(QTreeWidgetItem* parent, const QString& label, const QString& key)
{
    auto* item = parent ? new QTreeWidgetItem(parent, {label}) : new QTreeWidgetItem(tree_, {label});
    item->setData(kLabelColumn, kKeyRole, key);
    Qt::ItemFlags flags = Qt::ItemIsEnabled | Qt::ItemIsSelectable;
    if (!menuItemLocked(key)) {
        flags |= Qt::ItemIsUserCheckable;
    }
    item->setFlags(flags);
    showRowState(item);
}

void MenusTab::showRowState(QTreeWidgetItem* item)
{
    const QString key = item->data(kLabelColumn, kKeyRole).toString();
    const MenuItemState state = working_.value(key);
    const QSignalBlocker blocker(tree_);
    item->setCheckState(kVisibilityColumn,
                        state.visible || menuItemLocked(key) ? Qt::Checked : Qt::Unchecked);
    item->setText(kColourColumn, colourLabel(state.colour));
    const QColor colour = menuColour(state.colour);
    item->setBackground(kColourColumn, colour.isValid() ? QBrush(colour) : QBrush());
}

void MenusTab::editColourOf(QTreeWidgetItem* item)
{
    if (!item) {
        return;
    }
    const QString key = item->data(kLabelColumn, kKeyRole).toString();
    if (key.isEmpty()) {
        return;
    }
    auto* editor = new QComboBox(tree_);
    editor->setObjectName(QStringLiteral("menusColourEditor"));
    editor->addItem(tr("None"), QString());
    for (const MenuColour& colour : menuColours()) {
        editor->addItem(QCoreApplication::translate("pictura::MenuSets", colour.label),
                        QString::fromLatin1(colour.id));
    }
    editor->setCurrentIndex(qMax(0, editor->findData(working_.value(key).colour)));
    connect(editor, &QComboBox::currentIndexChanged, this, [this, editor, key](int index) {
        MenuItemState state = working_.value(key);
        state.colour = editor->itemData(index).toString();
        setItemState(key, state);
    });
    tree_->setItemWidget(item, kColourColumn, editor);
    colourEditor_ = editor;
}

void MenusTab::setItemState(const QString& key, const MenuItemState& state)
{
    if (state.isDefault()) {
        working_.remove(key);
    } else {
        working_.insert(key, state);
    }
    if (QTreeWidgetItem* item = rowFor(key)) {
        showRowState(item);
    }
    notice_->clear();
    refreshSetCombo();
}

QTreeWidgetItem* MenusTab::rowFor(const QString& key) const
{
    for (QTreeWidgetItemIterator it(tree_); *it; ++it) {
        if ((*it)->data(kLabelColumn, kKeyRole).toString() == key) {
            return *it;
        }
    }
    return nullptr;
}

MenuItems MenusTab::setItems(const QString& name) const
{
    MenuSet set;
    if (!name.isEmpty()) {
        loadMenuSet(name, &set);
    }
    return set.items;
}

bool MenusTab::modified() const
{
    return working_ != baseline_;
}

void MenusTab::populateSetCombo()
{
    const QSignalBlocker blocker(setCombo_);
    setCombo_->clear();
    setCombo_->addItem(defaultShortcutSetLabel(), QString());
    for (const QString& name : menuSetNames()) {
        setCombo_->addItem(name, name);
    }
    const int index = setCombo_->findData(activeSet_);
    setCombo_->setCurrentIndex(index < 0 ? 0 : index);
    refreshSetCombo();
}

void MenusTab::refreshSetCombo()
{
    const int index = setCombo_->findData(activeSet_);
    if (index >= 0) {
        const QString label = activeSet_.isEmpty() ? defaultShortcutSetLabel() : activeSet_;
        setCombo_->setItemText(index, modified() ? label + tr(" (modified)") : label);
    }
    deleteSetButton_->setEnabled(!activeSet_.isEmpty());
}

void MenusTab::chooseSet(int index)
{
    const QString target = setCombo_->itemData(index).toString();
    if (index < 0 || target == activeSet_) {
        return;
    }
    if (modified()) {
        QMessageBox box(QMessageBox::Question, window()->windowTitle(),
                        tr("Save changes to the current menu set?"),
                        QMessageBox::Save | QMessageBox::Discard | QMessageBox::Cancel, this);
        box.button(QMessageBox::Discard)->setText(tr("Don't Save"));
        const int answer = box.exec();
        if (answer == QMessageBox::Cancel || (answer == QMessageBox::Save && !saveSet())) {
            const QSignalBlocker blocker(setCombo_);
            setCombo_->setCurrentIndex(qMax(0, setCombo_->findData(activeSet_)));
            return;
        }
    }
    loadSet(target);
}

void MenusTab::loadSet(const QString& name)
{
    activeSet_ = name;
    working_ = baseline_ = setItems(name);
    populateSetCombo();
    buildRows();
}

bool MenusTab::saveSet()
{
    if (activeSet_.isEmpty()) {
        return saveSetAs();
    }
    QString error;
    if (!saveMenuSet({activeSet_, working_}, &error)) {
        notice_->setText(error);
        return false;
    }
    baseline_ = working_;
    refreshSetCombo();
    return true;
}

bool MenusTab::saveSetAs()
{
    bool ok = false;
    const QString current = activeSet_.isEmpty() ? defaultShortcutSetLabel() : activeSet_;
    const QString name = QInputDialog::getText(this, tr("Save Set As"), tr("Set name:"),
                                               QLineEdit::Normal, tr("%1 copy").arg(current), &ok)
                             .trimmed();
    if (!ok) {
        return false;
    }
    const QString refusal = shortcutSetNameError(name);
    if (!refusal.isEmpty()) {
        notice_->setText(refusal);
        return false;
    }
    if (menuSetExists(name)
        && QMessageBox::question(this, window()->windowTitle(),
                                 tr("Replace the existing menu set \"%1\"?").arg(name))
            != QMessageBox::Yes) {
        return false;
    }
    QString error;
    if (!saveMenuSet({name, working_}, &error)) {
        notice_->setText(error);
        return false;
    }
    activeSet_ = name;
    baseline_ = working_;
    populateSetCombo();
    return true;
}

void MenusTab::deleteSet()
{
    if (activeSet_.isEmpty()
        || QMessageBox::question(this, window()->windowTitle(),
                                 tr("Delete the menu set \"%1\"?").arg(activeSet_))
            != QMessageBox::Yes) {
        return;
    }
    deleteMenuSet(activeSet_);
    loadSet(QString());
}

void MenusTab::setScopeForTest(Scope scope)
{
    scopeCombo_->setCurrentIndex(scope == Scope::PanelMenus ? 1 : 0);
}

bool MenusTab::hasRowForTest(const QString& key) const
{
    return rowFor(key) != nullptr;
}

QString MenusTab::rowGroupForTest(const QString& key) const
{
    QTreeWidgetItem* item = rowFor(key);
    return item && item->parent() ? item->parent()->text(kLabelColumn) : QString();
}

bool MenusTab::rowVisibleForTest(const QString& key) const
{
    QTreeWidgetItem* item = rowFor(key);
    return item && item->checkState(kVisibilityColumn) == Qt::Checked;
}

bool MenusTab::visibilityEditableForTest(const QString& key) const
{
    QTreeWidgetItem* item = rowFor(key);
    return item && (item->flags() & Qt::ItemIsUserCheckable);
}

void MenusTab::setRowVisibleForTest(const QString& key, bool visible)
{
    if (QTreeWidgetItem* item = rowFor(key)) {
        item->setCheckState(kVisibilityColumn, visible ? Qt::Checked : Qt::Unchecked);
    }
}

QString MenusTab::rowColourForTest(const QString& key) const
{
    return working_.value(key).colour;
}

void MenusTab::setRowColourForTest(const QString& key, const QString& colour)
{
    QTreeWidgetItem* item = rowFor(key);
    if (!item) {
        return;
    }
    tree_->setCurrentItem(item);
    if (colourEditor_) {
        colourEditor_->setCurrentIndex(qMax(0, colourEditor_->findData(colour)));
    }
}

QString MenusTab::setLabelForTest() const
{
    return setCombo_->currentText();
}

QString MenusTab::noticeForTest() const
{
    return notice_->text();
}

} // namespace pictura

#include "moc_menus_tab.cpp"
