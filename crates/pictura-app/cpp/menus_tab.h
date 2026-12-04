#pragma once

#include "menu_sets.h"

#include <QtCore/QHash>
#include <QtWidgets/QWidget>

class QComboBox;
class QLabel;
class QPushButton;
class QTreeWidget;
class QTreeWidgetItem;

namespace pictura {

class CommandRegistry;

// The Menus tab of Edit > Keyboard Shortcuts and Menus (docs/02-ui-ux/menus.md):
// Application Menus and Panel Menus listed by menu or panel, each item with a
// Visibility toggle and a Colour. The tab edits a working copy measured
// against the active menu set, "(modified)" while they differ. Save Set, Save
// Set As and Delete Set write to disk at once, as the shortcut sets do.
class MenusTab : public QWidget {
    Q_OBJECT

public:
    enum class Scope { ApplicationMenus, PanelMenus };

    explicit MenusTab(CommandRegistry* registry, QWidget* parent = nullptr);

    // The active set (a name with no file is Photoshop Defaults) and the live
    // customization the working copy starts from.
    void setState(const QString& activeSet, const MenuItems& items);
    QString activeSet() const { return activeSet_; }
    MenuItems items() const { return working_; }

    // Test hooks. Rows are found by item key (menu_sets.h).
    void setScopeForTest(Scope scope);
    bool hasRowForTest(const QString& key) const;
    QString rowGroupForTest(const QString& key) const;
    bool rowVisibleForTest(const QString& key) const;
    bool visibilityEditableForTest(const QString& key) const;
    void setRowVisibleForTest(const QString& key, bool visible);
    QString rowColourForTest(const QString& key) const;
    void setRowColourForTest(const QString& key, const QString& colour);
    QComboBox* setComboForTest() const { return setCombo_; }
    QString setLabelForTest() const;
    QString noticeForTest() const;

private:
    void buildRows();
    QTreeWidgetItem* rowFor(const QString& key) const;
    QTreeWidgetItem* groupItem(QHash<QString, QTreeWidgetItem*>& groups, const QStringList& path);
    void addRow(QTreeWidgetItem* parent, const QString& label, const QString& key);
    void showRowState(QTreeWidgetItem* item);
    void editColourOf(QTreeWidgetItem* item);
    void setItemState(const QString& key, const MenuItemState& state);

    MenuItems setItems(const QString& name) const;
    bool modified() const;
    void populateSetCombo();
    void refreshSetCombo();
    void chooseSet(int index);
    void loadSet(const QString& name);
    bool saveSet();
    bool saveSetAs();
    void deleteSet();

    CommandRegistry* registry_ = nullptr;
    Scope scope_ = Scope::ApplicationMenus;
    MenuItems working_;
    MenuItems baseline_;
    QString activeSet_;

    QComboBox* scopeCombo_ = nullptr;
    QComboBox* setCombo_ = nullptr;
    QPushButton* deleteSetButton_ = nullptr;
    QTreeWidget* tree_ = nullptr;
    QComboBox* colourEditor_ = nullptr;
    QLabel* notice_ = nullptr;
};

} // namespace pictura
