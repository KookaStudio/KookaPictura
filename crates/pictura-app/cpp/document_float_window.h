#pragma once

#include <QtCore/QHash>
#include <QtCore/QList>
#include <QtCore/QPoint>
#include <QtCore/QRect>
#include <QtCore/QString>
#include <QtWidgets/QLabel>
#include <QtWidgets/QWidget>

#include <functional>
#include <optional>

class QAbstractButton;
class QMenu;
class QTabBar;
class QTabWidget;
class QTimer;
class QToolButton;
class QVBoxLayout;

namespace pictura {

class NumericField;
struct DocWindow;

// The MIME type of a floating window's dock drag (Ctrl+drag, and on Wayland
// every header drag and tear-out): it carries the document window to the tab
// strip.
inline constexpr char kDocumentWindowMimeType[] = "application/x-pictura-document-window";

// Mark `widget` (a document tab strip or a window header title) as showing the
// focused document or not, through its `documentFocus` property: the theme
// sets the focused document's label bold and greys every other one.
void setDocumentFocusStyle(QWidget* widget, bool focused);
// Whether `bar` paints tab `index` selected: its current tab, unless the bar
// does not hold the focused document, when it greys like the others.
bool paintTabAsSelected(const QTabBar* bar, int index);

// A document window header's title, shared by the floating window and the tile
// pane: the label elided to the title's own width, then the modified marker,
// which elision never drops. The tooltip holds the full label.
class DocumentWindowTitle : public QLabel {
public:
    explicit DocumentWindowTitle(QWidget* parent);

    void setFullText(const QString& label, bool dirty);
    // The unelided text: the label and, while modified, the marker.
    QString fullText() const { return label_ + marker_; }

protected:
    void resizeEvent(QResizeEvent* event) override;
    void changeEvent(QEvent* event) override;

private:
    void elide();

    QString label_;
    QString marker_;
};

// A floating document window: a header (label, modified marker, window
// controls) over a tab strip of document pages and a status bar, with a corner
// resize grip. It is a frameless `Qt::Window` top-level window parented to (so
// transient for) the frame, so the desktop shows it as its own object with the
// application icon; on macOS it is also a normal-level child window of the
// frame's, so dialogs open above it. `PanelFloat::setForceChildOverlayForTest`
// makes it a child overlay of the frame instead, for the offscreen geometry
// tests. The frame owns the document state; the float only reports what the
// user does to it.
class DocumentFloatWindow : public QWidget {
    Q_OBJECT

public:
    // The header strip's height; Cascade steps by it.
    static constexpr int kHeaderHeight = 24;

    explicit DocumentFloatWindow(QWidget* frame);

    // Host `page` for `window` as a tab. The page is reparented into the float.
    void addPage(DocWindow* window, QWidget* page, const QString& label);
    void removePage(DocWindow* window);
    // Detach `window`'s page from the tabs without deleting it, and re-attach
    // it at `index` (used when a full-screen mode borrows the page).
    QWidget* takePage(DocWindow* window);
    void insertPage(DocWindow* window, QWidget* page, int index, const QString& label);
    int indexOfWindow(const DocWindow* window) const;
    // The active page, or null when the float hosts none.
    QWidget* page() const;
    QList<DocWindow*> windows() const { return windows_; }
    DocWindow* activeWindow() const;
    void setActiveWindow(DocWindow* window);
    // Update `window`'s tab text; when it is the active tab, the header too.
    void setPageLabel(const DocWindow* window, const QString& label, bool dirty);

    // The header shows `label` elided to its width, then the modified marker.
    void setLabel(const QString& label, bool dirty);
    // The unelided header text: the label and, while modified, the marker.
    QString headerText() const;
    // Whether the focused document is this float's active page: its header
    // title and tab strip are styled through `setDocumentFocusStyle`.
    void setDocumentFocus(bool focused);
    QWidget* header() const { return header_; }
    QWidget* headerIcon() const;
    QWidget* headerTitle() const;
    // The tab strip, hidden while the float hosts a single document: the
    // header already names it.
    QTabBar* tabBar() const;
    QAbstractButton* closeButton() const;
    QAbstractButton* minimizeButton() const;
    QAbstractButton* maximizeButton() const;
    QWidget* zoomField() const;
    QWidget* docSizesLabel() const;
    QWidget* readoutLabel() const { return docSizesLabel(); }
    QToolButton* statusOptionsButton() const;
    QMenu* readoutMenu() const;
    QString readoutKey() const { return readoutKey_; }
    bool setReadout(const QString& key);

    // The status bar's readouts: the window's zoom as an integer percent and
    // the selected document readout text.
    void setStatusReadouts(int zoomPercent, const QString& readout);

    bool isMaximized() const { return maximized_; }
    // Maximize to the screen's available area, or restore the previous
    // geometry. Minimize sends the window to the taskbar.
    void setMaximized(bool maximized);

    // Geometry in global coordinates, whichever way the float is hosted.
    QRect globalGeometry() const;
    void setGlobalGeometry(const QRect& geometry);

    // A header drag: `beginDrag` keeps the pointer's offset into the float,
    // `dragTo` moves the float under the pointer, and `endDrag` reports the
    // release when the pointer moved. The tab strip's tear-out drives the same
    // three calls. Past the drag threshold, a top-level float that moves by
    // window drag hands the drag to `onWindowDragRequested` instead.
    void beginDrag(const QPoint& globalPos);
    void dragTo(const QPoint& globalPos);
    void endDrag(const QPoint& globalPos);

    // True where a top-level float's header drag is a drag-and-drop that
    // carries the window, which the compositor moves with the pointer: on
    // Wayland, where a client can't place its own top-level window, or while
    // the test override is on. X11 moves the float by hand, and the release
    // over the tab strip docks it.
    static bool movesByWindowDrag();
    static void setWindowDragForTest(bool on);

    // The window was activated or its header pressed.
    std::function<void()> onActivated;
    // The status bar's zoom field committed a percentage.
    std::function<void(double)> onZoomCommitted;
    std::function<void()> onCloseRequested;
    std::function<void(const QPoint& globalPos)> onContextMenu;
    // A header drag moved the float by hand with the pointer at `globalPos`.
    std::function<void(const QPoint& globalPos)> onDragMoved;
    // A header drag that moved ended at `globalPos`.
    std::function<void(const QPoint& globalPos)> onDragReleased;
    // A plain header drag of a top-level float that moves by window drag
    // passed the drag threshold: carry the window as drag-and-drop, held at
    // `grabOffset` in the float's own coordinates.
    std::function<void(const QPoint& grabOffset)> onWindowDragRequested;
    // A Ctrl+drag on the header passed the drag threshold: carry the window
    // as drag-and-drop.
    std::function<void()> onDockDragRequested;
    // The header was double-clicked.
    std::function<void()> onDockRequested;
    // A tab became current.
    std::function<void(DocWindow* window)> onTabActivated;
    // A tab's close control was clicked.
    std::function<void(DocWindow* window)> onTabCloseRequested;
    // The footer readout key changed or a live readout timer fired.
    std::function<void()> onReadoutChanged;

protected:
    bool event(QEvent* event) override;
    bool eventFilter(QObject* watched, QEvent* event) override;
    void keyPressEvent(QKeyEvent* event) override;
    void keyReleaseEvent(QKeyEvent* event) override;
    void resizeEvent(QResizeEvent* event) override;

private:
    void updateWindowButtons();
    // Forget the claimed key and stop watching the application's key presses.
    void releaseClaimedKey();

    QWidget* header_ = nullptr;
    QLabel* icon_ = nullptr;
    DocumentWindowTitle* title_ = nullptr;
    QToolButton* minimize_ = nullptr;
    QToolButton* maximize_ = nullptr;
    QToolButton* close_ = nullptr;
    QTabWidget* tabs_ = nullptr;
    QHash<DocWindow*, QWidget*> pages_;
    QList<DocWindow*> windows_;
    QWidget* statusBar_ = nullptr;
    NumericField* zoom_ = nullptr;
    QLabel* docSizes_ = nullptr;
    QToolButton* statusOptions_ = nullptr;
    QMenu* readoutMenu_ = nullptr;
    QTimer* readoutTimer_ = nullptr;
    QString readoutKey_ = QStringLiteral("dimensions");
    QWidget* grip_ = nullptr;
    bool dragging_ = false;
    bool dragMoved_ = false;
    bool maximized_ = false;
    QRect restoreGeometry_;
    QPoint dragStart_;
    QPoint grabOffset_;
    // The key whose frame shortcut fired from its ShortcutOverride; its key
    // press is swallowed (through an application event filter) when it comes.
    std::optional<QKeyCombination> claimedKey_;
};

} // namespace pictura
