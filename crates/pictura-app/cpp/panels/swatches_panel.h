#pragma once

#include "preset_store.h"

#include <QtCore/QList>
#include <QtCore/QPoint>
#include <QtCore/QRect>
#include <QtCore/QSize>
#include <QtCore/QSet>
#include <QtCore/QString>
#include <QtGui/QColor>
#include <QtWidgets/QWidget>

class QToolButton;
class QMenu;
class QLineEdit;
class QScrollArea;

namespace pictura {

class ColorState;
class PresetStore;

// One colour in the Swatches panel; the name is what the tooltip shows.
struct Swatch {
    QColor color;
    QString name;
    quint64 presetId = 0;
    QString group{};
};

// The reflowing grid of colour squares. How many fit on a row follows the
// width it is given, so the panel can show more per row as it is dragged wider.
class SwatchGrid : public QWidget {
    Q_OBJECT

public:
    enum class DisplayMode { TextOnly, SmallThumbnail, LargeThumbnail, SmallList, LargeList, TinyThumbnail };

    explicit SwatchGrid(QWidget* parent = nullptr);

    void setDisplayMode(DisplayMode mode);
    DisplayMode displayMode() const { return displayMode_; }

    const QList<Swatch>& swatches() const { return swatches_; }
    void setSwatches(QList<Swatch> swatches);
    void setLibrary(QList<Swatch> swatches, SwatchGroups groups);
    void setSearch(const QString& text);
    QString groupAt(const QPoint& pos) const;
    QSet<quint64> selectedSwatches() const;
    const QSet<QString>& selectedGroups() const { return selectedGroups_; }
    void selectAt(const QPoint& pos);
    void markGroup(const QString& group);
    void setCompact(bool compact) { compact_ = compact; }
    void addSwatch(const Swatch& swatch);
    bool removeSwatch(int index);
    void renameSwatch(int index, const QString& name);
    void setPresetIds(const QList<quint64>& ids);

    // The next unused "Swatch N" name, counting the names already in the grid.
    QString nextSwatchName() const;

    static QList<Swatch> defaultSwatches();

    int indexAt(const QPoint& pos) const;
    int heightFor(int width) const;
    int columnsForWidth(int width) const;
    QSize sizeHint() const override;
    QSize minimumSizeHint() const override;

    int current() const { return current_; }

signals:
    void foregroundPicked(const QColor& color);
    void backgroundPicked(const QColor& color);
    void newSwatchRequested();
    void renameSwatchRequested(int index);
    void currentChanged(int index);
    void countChanged();
    void selectionChanged();
    void groupDisclosureRequested(const QString& id);
    void groupRenameRequested(const QString& id);
    void moveRequested(const QString& parent, quint64 beforeColor, const QString& beforeGroup);

protected:
    void keyPressEvent(QKeyEvent* event) override;
    void paintEvent(QPaintEvent* event) override;
    void mousePressEvent(QMouseEvent* event) override;
    void mouseDoubleClickEvent(QMouseEvent* event) override;
    void mouseMoveEvent(QMouseEvent* event) override;
    void mouseReleaseEvent(QMouseEvent* event) override;
    void dragEnterEvent(QDragEnterEvent* event) override;
    void dragMoveEvent(QDragMoveEvent* event) override;
    void dropEvent(QDropEvent* event) override;
    void resizeEvent(QResizeEvent* event) override;
    bool event(QEvent* event) override;

private:
    struct LayoutItem {
        QRect rect;
        int swatch = -1;
        int group = -1;
        bool expanded = false;
    };

    const QList<LayoutItem>& layoutFor(int width) const;
    LayoutItem itemAt(const QPoint& pos) const;
    void invalidateLayout();
    void selectColor(int index, Qt::KeyboardModifiers modifiers);
    void selectGroup(const QString& group, Qt::KeyboardModifiers modifiers);
    int cellSide() const;
    int rowHeight() const;
    bool gridLayout() const;

    QList<Swatch> swatches_;
    SwatchGroups groups_;
    QSet<quint64> selectedIds_;
    QSet<QString> selectedGroups_;
    QString search_;
    QPoint pressPoint_;
    quint64 anchor_ = 0;
    int pressedSwatch_ = -1;
    bool dragging_ = false;
    bool compact_ = false;
    mutable int layoutWidth_ = -1;
    mutable QList<LayoutItem> layout_;
    int current_ = -1;
    DisplayMode displayMode_ = DisplayMode::SmallThumbnail;
};

// CS6's Swatches panel: the grid and its footer. Click a swatch for the
// foreground, ctrl-click for the background, alt-click to delete; the empty
// space past the last swatch adds one from the foreground.
class SwatchesPanel : public QWidget {
    Q_OBJECT

public:
    explicit SwatchesPanel(ColorState* state, QWidget* parent = nullptr);

    SwatchGrid* grid() const { return grid_; }

    // Add a swatch from the foreground colour; an empty `name` uses its hex.
    void addSwatchFromForeground();
    void deleteCurrentSwatch();

    // Restore the built-in default palette.
    void resetSwatches();
    void attachPresetStore(PresetStore& store);
    void runPresetCommand(const QString& action);
    void updatePanelMenu(QMenu* menu);

private:
    void showContextMenu(const QPoint& at);
    void refreshPresetGrid();
    void createSwatchPreset(bool bypassPrompt);
    void createGroup();
    void renameGroup(const QString& id);
    void toggleGroup(const QString& id);
    void moveSelection(const QString& parent, quint64 beforeColor, const QString& beforeGroup);
    void exportSelection(bool exchange);
    void rememberColor(const QColor& color);
    void refreshRecents();
    void setVisibility(bool search, bool visible);
    bool writeLibrary(PresetRows rows, SwatchGroups groups);
    int selectionSize() const;
    void renameSwatch(int index);
    void setDisplayMode(SwatchGrid::DisplayMode mode);

    ColorState* state_ = nullptr;
    SwatchGrid* grid_ = nullptr;
    SwatchGrid* recents_ = nullptr;
    QLineEdit* search_ = nullptr;
    QScrollArea* recentStrip_ = nullptr;
    QList<QColor> recentColors_;
    QToolButton* deleteButton_ = nullptr;
    PresetStore* presets_ = nullptr;
    bool updatingPresets_ = false;
};

} // namespace pictura
