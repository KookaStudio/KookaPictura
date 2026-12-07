#pragma once

#include <QtWidgets/QWidget>

class QLabel;
class QListWidget;
class QMenu;
class QListWidgetItem;
class QAction;
class QToolButton;

namespace pictura {

class PictureView;
struct ToolServices;

// Window > Paths: the active shape layer's "<Layer> Shape Path", the saved
// paths, and the temporary Work Path (italic), each with a thumbnail. The
// selected row is the path the Pen group and the path selection tools edit and
// the only one shown; clicking empty space hides them all. Double-click the
// Work Path to save it, a saved path to rename it. The footer fills the path
// with the foreground, strokes it with the current brush, loads it as a
// selection (nonzero winding), and makes or deletes paths; the row menu adds
// Duplicate Path and a feathered Make Selection. Make Work Path traces the
// selection (Alt-click asks for the tolerance). The panel menu adds Clipping
// Path (the designated row is bold) and Panel Options' thumbnail size, an
// app-wide preference. Ported from photorust's PathsPanel.
// ponytail: Fill / Stroke Path run with the current settings; their option
// dialogs and the Subpath variants are not wired.
class PathsPanel : public QWidget {
    Q_OBJECT

public:
    explicit PathsPanel(QWidget* parent = nullptr);

    void setView(PictureView* view);
    // Supplies the foreground and brush for Fill / Stroke Path; without it they
    // use black and a 5 px hard round brush.
    void setToolServices(const ToolServices* tools) { tools_ = tools; }
    void refresh();

    // The footer actions on the selected row; false when nothing happened.
    // `name` empty takes the next free "Path n".
    bool newPath(const QString& name = QString());
    bool deletePath();
    // `name` empty takes "<name> copy".
    bool duplicatePath(const QString& name = QString());
    bool saveWorkPath(const QString& name);
    bool fillPath();
    bool strokePath();
    bool loadSelection(double feather = 0.0);
    // Trace the selection into the Work Path within `tolerance` px, which is
    // remembered as the button's tolerance.
    bool makeWorkPath(double tolerance);

    // The dialogs behind the panel menu and the Alt-clicked buttons.
    void openNewPathDialog();
    void openDuplicatePathDialog();
    void openSavePathDialog();
    void openMakeSelectionDialog();
    void openMakeWorkPathDialog();
    void openClippingPathDialog();
    void openPanelOptions();

    // Enable and bind the transcribed panel-menu rows for the current state.
    void updatePanelMenu(QMenu* menu);

    double workPathTolerance() const { return tolerance_; }
    // Panel Options thumbnail size: 0 None, 1 Small, 2 Medium, 3 Large.
    int thumbnailSizeIndex() const { return thumbSizeIndex_; }
    void setThumbnailSizeIndex(int index);

    QListWidget* listForTest() const { return list_; }
    QToolButton* makeWorkPathButtonForTest() const { return makeWork_; }

private:
    // A row's Qt::UserRole value: a saved path's index, or one of these.
    static constexpr int kWorkRow = -1;
    static constexpr int kShapeRow = -3;
    // The selected layer's vector mask; the same index the path list bridge
    // uses for it.
    static constexpr int kMaskRow = -4;

    int selectedRow() const;
    // Run `command` on the selected row's path, pointing the path calls at the
    // shape layer's outline for the shape row.
    template <typename Command>
    bool onSelected(Command command);
    void onSelectionChanged();
    void onItemChanged(QListWidgetItem* item);
    void onDoubleClicked(QListWidgetItem* item);
    void onContextMenu(const QPoint& pos);
    void updateFooter();
    void onMakeWorkPathClicked();
    QAction* panelAction(QMenu* menu, const char* label) const;
    bool eventFilter(QObject* watched, QEvent* event) override;

    PictureView* view_ = nullptr;
    const ToolServices* tools_ = nullptr;
    QListWidget* list_ = nullptr;
    QLabel* empty_ = nullptr;
    QToolButton* fill_ = nullptr;
    QToolButton* stroke_ = nullptr;
    QToolButton* load_ = nullptr;
    QToolButton* makeWork_ = nullptr;
    QToolButton* add_ = nullptr;
    QToolButton* remove_ = nullptr;
    // refresh() rewrites the list; its signals must not write back.
    bool updating_ = false;
    // Make Work Path's last tolerance, CS6's 2 px to start.
    double tolerance_ = 2.0;
    int thumbSizeIndex_ = 2;
};

} // namespace pictura
