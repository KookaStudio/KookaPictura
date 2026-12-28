#include "accessibility.h"
#include "document_float_window.h"
#include "document_window.h"
#include "icons.h"
#include "native_window_macos.h"
#include "native_window_x11.h"
#include "status_readouts.h"

#include "api/engine_bridge.h"
#include "panels/numeric_field.h"
#include "panels/panel_column.h"
#include "tab_spinner.h"
#include "theme.h"

#include <QtCore/QCoreApplication>
#include <QtCore/QScopedValueRollback>
#include <QtCore/QSignalBlocker>
#include <QtCore/QTimer>
#include <QtGui/QContextMenuEvent>
#include <QtGui/QFontMetrics>
#include <QtGui/QGuiApplication>
#include <QtGui/QAction>
#include <QtGui/QActionGroup>
#include <QtGui/QKeyEvent>
#include <QtGui/QMouseEvent>
#include <QtGui/QShortcut>
#include <QtGui/private/qkeymapper_p.h>
#include <QtGui/QPainter>
#include <QtGui/QResizeEvent>
#include <QtGui/QScreen>
#include <QtWidgets/QApplication>
#include <QtWidgets/QHBoxLayout>
#include <QtWidgets/QLabel>
#include <QtWidgets/QMenu>
#include <QtWidgets/QMenuBar>
#include <QtWidgets/QStyle>
#include <QtWidgets/QStyleOptionTab>
#include <QtWidgets/QTabBar>
#include <QtWidgets/QTabWidget>
#include <QtWidgets/QToolButton>
#include <QtWidgets/QVBoxLayout>

namespace pictura {

namespace {

constexpr int kGripSize = 14;
constexpr int kMinWidth = 160;
constexpr int kMinHeight = 120;

bool gWindowDragForTest = false;

// The bounds a float may be moved or grown in: the frame's rect for a child
// overlay, the screen's available area for a top-level window.
QRect floatBounds(const QWidget* floating)
{
    if (!floating->isWindow()) {
        const QWidget* host = floating->parentWidget();
        return host ? QRect(host->mapToGlobal(QPoint(0, 0)), host->size()) : QRect();
    }
    QScreen* screen = floating->screen();
    if (!screen) {
        screen = QGuiApplication::primaryScreen();
    }
    return screen ? screen->availableGeometry() : QRect();
}

// Qt's rule for a window shortcut on an action: a widget showing it lives in
// `frame`, or a menu showing it is itself shown there through its menu action.
// A dialog's or a floating panel's widgets are their own windows.
bool actionShownIn(const QAction* action, const QWidget* frame, int depth = 0)
{
    if (depth > 16) {
        return false;
    }
    for (const QObject* object : action->associatedObjects()) {
        if (const auto* menu = qobject_cast<const QMenu*>(object)) {
            if (actionShownIn(menu->menuAction(), frame, depth + 1)) {
                return true;
            }
            continue;
        }
        const auto* widget = qobject_cast<const QWidget*>(object);
        if (!widget || widget->window() != frame || !widget->isEnabled()) {
            continue;
        }
        const auto* bar = qobject_cast<const QMenuBar*>(widget);
        if (widget->isVisible() || (bar && bar->isNativeMenuBar())) {
            return true;
        }
    }
    return false;
}

// The frame's window shortcuts that `event` matches, as Qt's shortcut map
// would match them were the frame the active window. Application shortcuts
// are Qt's own to fire while a float has focus, so they are not listed.
struct FrameShortcuts {
    QList<QAction*> actions;
    QList<QShortcut*> shortcuts;
    qsizetype count() const { return actions.size() + shortcuts.size(); }
};

FrameShortcuts frameShortcutsFor(const QWidget* frame, QKeyEvent* event)
{
    FrameShortcuts found;
    QList<QKeyCombination> candidates = QKeyMapper::possibleKeys(event);
    for (const QKeyCombination candidate : QList<QKeyCombination>(candidates)) {
        if (candidate.keyboardModifiers() & Qt::KeypadModifier) {
            candidates << QKeyCombination(candidate.keyboardModifiers() & ~Qt::KeypadModifier,
                                          candidate.key());
        }
    }
    // ponytail: single-chord sequences only. The shortcut editor records one
    // key combination and no default binding has two, so a multi-chord frame
    // binding would not fire from a float.
    const auto matches = [&candidates](const QList<QKeySequence>& keys) {
        for (const QKeySequence& key : keys) {
            if (key.count() == 1 && candidates.contains(key[0])) {
                return true;
            }
        }
        return false;
    };
    for (QAction* action : frame->findChildren<QAction*>()) {
        if (action->shortcutContext() == Qt::WindowShortcut && action->isEnabled()
            && action->isVisible() && matches(action->shortcuts())
            && actionShownIn(action, frame)) {
            found.actions << action;
        }
    }
    for (QShortcut* shortcut : frame->findChildren<QShortcut*>()) {
        const auto* owner = qobject_cast<const QWidget*>(shortcut->parent());
        if (owner && shortcut->context() == Qt::WindowShortcut && shortcut->isEnabled()
            && owner->window() == frame && owner->isVisible() && owner->isEnabled()
            && matches(shortcut->keys())) {
            found.shortcuts << shortcut;
        }
    }
    return found;
}

// Fire the one matched shortcut as the shortcut map would. An ambiguous key
// fires nothing, and an auto-repeat press only a shortcut that repeats.
void fireFrameShortcut(const FrameShortcuts& found, bool autoRepeat)
{
    if (found.count() != 1) {
        return;
    }
    if (!found.actions.isEmpty()) {
        QAction* action = found.actions.first();
        if (!autoRepeat || action->autoRepeat()) {
            action->activate(QAction::Trigger);
        }
        return;
    }
    QShortcut* shortcut = found.shortcuts.first();
    if (!autoRepeat || shortcut->autoRepeat()) {
        emit shortcut->activated();
    }
}

// A 16 px header control drawn from `iconId`, like the tab close button.
QToolButton* makeHeaderButton(const QString& objectName, const QString& iconId,
                              const QString& tooltip, QWidget* parent)
{
    auto* button = new QToolButton(parent);
    button->setObjectName(objectName);
    button->setIcon(pictura::icon(iconId));
    button->setIconSize(QSize(12, 12));
    button->setFixedSize(16, 16);
    button->setAutoRaise(true);
    button->setCursor(pictura::cursor(Qt::ArrowCursor));
    button->setToolTip(tooltip);
    return button;
}

// The header: press activates the window and starts a drag (with Ctrl, a
// dock drag), a double-click asks to dock, a right-click asks for the header
// menu.
class DocumentFloatHeader : public QWidget {
public:
    explicit DocumentFloatHeader(DocumentFloatWindow* floating)
        : QWidget(floating), floating_(floating)
    {
        setFocusPolicy(Qt::TabFocus);
        accessibility::setPaintedRole(this, QAccessible::TitleBar);
        setAccessibleName(tr("Floating document"));
        setAccessibleDescription(tr("Space activates, arrows move and Return docks."));
        setObjectName(QStringLiteral("documentFloatHeader"));
        setAttribute(Qt::WA_StyledBackground, true);
        setFixedHeight(DocumentFloatWindow::kHeaderHeight);
    }

protected:
    void keyPressEvent(QKeyEvent* event) override
    {
        const auto delta = accessibility::arrowDelta(event);
        if (event->key() == Qt::Key_Return && floating_->onDockRequested)
            floating_->onDockRequested();
        else if (event->key() == Qt::Key_Space && floating_->onActivated)
            floating_->onActivated();
        else if (!delta.isNull())
            floating_->setGlobalGeometry(floating_->globalGeometry().translated((delta * 100).toPoint()));
        else
            QWidget::keyPressEvent(event);
    }

    void mousePressEvent(QMouseEvent* event) override
    {
        if (floating_->onActivated) {
            floating_->onActivated();
        }
        dockDragArmed_ = false;
        if (event->button() == Qt::LeftButton) {
            if (event->modifiers() & Qt::ControlModifier) {
                dockDragArmed_ = true;
                dockDragStart_ = event->globalPosition().toPoint();
            } else {
                floating_->beginDrag(event->globalPosition().toPoint());
            }
        }
        event->accept();
    }

    void mouseMoveEvent(QMouseEvent* event) override
    {
        if (!(event->buttons() & Qt::LeftButton)) {
            event->accept();
            return;
        }
        const QPoint globalPos = event->globalPosition().toPoint();
        if (!dockDragArmed_) {
            floating_->dragTo(globalPos);
        } else if ((globalPos - dockDragStart_).manhattanLength()
                   >= QApplication::startDragDistance()) {
            dockDragArmed_ = false;
            if (floating_->onDockDragRequested) {
                floating_->onDockDragRequested();
            }
        }
        event->accept();
    }

    void mouseReleaseEvent(QMouseEvent* event) override
    {
        if (event->button() == Qt::LeftButton) {
            dockDragArmed_ = false;
            floating_->endDrag(event->globalPosition().toPoint());
        }
        event->accept();
    }

    void mouseDoubleClickEvent(QMouseEvent* event) override
    {
        // The frame docks the float, which hides it and deletes it later, so
        // nothing here touches it afterwards.
        if (event->button() == Qt::LeftButton && floating_->onDockRequested) {
            floating_->onDockRequested();
        }
        event->accept();
    }

    void contextMenuEvent(QContextMenuEvent* event) override
    {
        if (floating_->onContextMenu) {
            floating_->onContextMenu(event->globalPos());
        }
        event->accept();
    }

private:
    DocumentFloatWindow* floating_;
    bool dockDragArmed_ = false;
    QPoint dockDragStart_;
};

// A bottom-right grip that grows or shrinks the float within its bounds,
// following `PanelEdgeGrip`: the press keeps the start geometry and each move
// maps from it.
class DocumentFloatGrip : public QWidget {
public:
    explicit DocumentFloatGrip(DocumentFloatWindow* floating)
        : QWidget(floating), floating_(floating)
    {
        setFocusPolicy(Qt::TabFocus);
        accessibility::setPaintedRole(this, QAccessible::Grip);
        setAccessibleName(tr("Resize floating document"));
        setObjectName(QStringLiteral("documentFloatSizeGrip"));
        setCursor(pictura::cursor(Qt::SizeFDiagCursor));
        setFixedSize(kGripSize, kGripSize);
    }

protected:
    void keyPressEvent(QKeyEvent* event) override
    {
        if (!accessibility::resizeGrip(this, event))
            QWidget::keyPressEvent(event);
    }

    void paintEvent(QPaintEvent*) override
    {
        QPainter painter(this);
        painter.setPen(palette().color(QPalette::WindowText));
        for (int i = 0; i < 3; ++i) {
            const int offset = 3 + i * 4;
            painter.drawLine(width() - offset, height() - 2, width() - 2, height() - offset);
        }
    }

    void mousePressEvent(QMouseEvent* event) override
    {
        if (event->button() == Qt::LeftButton) {
            pressGlobal_ = event->globalPosition().toPoint();
            startGeometry_ = floating_->globalGeometry();
        }
        event->accept();
    }

    void mouseMoveEvent(QMouseEvent* event) override
    {
        if (!(event->buttons() & Qt::LeftButton)) {
            return;
        }
        const QPoint delta = event->globalPosition().toPoint() - pressGlobal_;
        const QRect bounds = floatBounds(floating_);
        int width = startGeometry_.width() + delta.x();
        int height = startGeometry_.height() + delta.y();
        if (bounds.isValid()) {
            width = qMin(width, bounds.right() - startGeometry_.left() + 1);
            height = qMin(height, bounds.bottom() - startGeometry_.top() + 1);
        }
        floating_->resize(QSize(width, height).expandedTo(floating_->minimumSize()));
        event->accept();
    }

    void mouseReleaseEvent(QMouseEvent* event) override { event->accept(); }

private:
    DocumentFloatWindow* floating_;
    QPoint pressGlobal_;
    QRect startGeometry_;
};

// The float's tab strip: while the float does not hold the focused document,
// its current tab paints like the others (sizes stay those of a selected tab,
// so the bold label fits when focus returns).
class DocumentFloatTabBar : public QTabBar {
public:
    using QTabBar::QTabBar;

protected:
    void paintEvent(QPaintEvent* event) override
    {
        QScopedValueRollback<bool> guard(painting_, true);
        QTabBar::paintEvent(event);
    }

    void initStyleOption(QStyleOptionTab* option, int index) const override
    {
        QTabBar::initStyleOption(option, index);
        if (painting_ && !paintTabAsSelected(this, index)) {
            option->state &= ~QStyle::State_Selected;
        }
    }

private:
    bool painting_ = false;
};

class DocumentFloatTabs : public QTabWidget {
public:
    explicit DocumentFloatTabs(QWidget* parent)
        : QTabWidget(parent)
    {
        setTabBar(new DocumentFloatTabBar(this));
    }
};

} // namespace

void setDocumentFocusStyle(QWidget* widget, bool focused)
{
    if (!widget || widget->property("documentFocus") == QVariant(focused)) {
        return;
    }
    widget->setProperty("documentFocus", focused);
    // A tab bar reads the property when it paints (`paintTabAsSelected`):
    // repolishing one resets the font its tabs are measured and elided with.
    if (!qobject_cast<QTabBar*>(widget)) {
        widget->style()->unpolish(widget);
        widget->style()->polish(widget);
    }
    widget->update();
}

bool paintTabAsSelected(const QTabBar* bar, int index)
{
    return index == bar->currentIndex() && bar->property("documentFocus") != QVariant(false);
}

DocumentWindowTitle::DocumentWindowTitle(QWidget* parent)
    : QLabel(parent)
{
    setObjectName(QStringLiteral("documentFloatTitle"));
    setProperty("picturaUserLabel", true);
    setAttribute(Qt::WA_TransparentForMouseEvents, true);
    setSizePolicy(QSizePolicy::Ignored, QSizePolicy::Preferred);
}

void DocumentWindowTitle::setFullText(const QString& label, bool dirty)
{
    label_ = label;
    marker_ = dirty ? QStringLiteral(" *") : QString();
    setToolTip(label);
    elide();
}

void DocumentWindowTitle::resizeEvent(QResizeEvent* event)
{
    QLabel::resizeEvent(event);
    elide();
}

void DocumentWindowTitle::changeEvent(QEvent* event)
{
    QLabel::changeEvent(event);
    // The focus style changes the weight, and so the width the label needs.
    if (event->type() == QEvent::FontChange) {
        elide();
    }
}

void DocumentWindowTitle::elide()
{
    const QFontMetrics metrics(font());
    const int available = qMax(0, width() - metrics.horizontalAdvance(marker_));
    setText(metrics.elidedText(label_, Qt::ElideRight, available) + marker_);
}

DocumentFloatWindow::DocumentFloatWindow(QWidget* frame)
    : QWidget(frame)
{
    setObjectName(QStringLiteral("documentFloatWindow"));
    setProperty("picturaUserLabel", true);
    if (PanelFloat::childOverlayForcedForTest()) {
        setWindowFlags(Qt::Widget);
    } else {
        // A normal top-level window (not a tool window) so the desktop shows it
        // as its own object, with the application icon, and can minimize it to
        // the taskbar. It stays transient for the frame through its parent.
        setWindowFlags(Qt::Window | Qt::FramelessWindowHint);
        setWindowIcon(pictura::icon(QStringLiteral("app")));
    }
    setAttribute(Qt::WA_StyledBackground, true);
    setMinimumSize(kMinWidth, kMinHeight);

    auto* layout = new QVBoxLayout(this);
    layout->setContentsMargins(1, 1, 1, 1);
    layout->setSpacing(0);

    header_ = new DocumentFloatHeader(this);
    auto* headerLayout = new QHBoxLayout(header_);
    headerLayout->setContentsMargins(8, 0, 4, 0);
    headerLayout->setSpacing(4);
    icon_ = new QLabel(header_);
    icon_->setObjectName(QStringLiteral("documentFloatIcon"));
    icon_->setFixedSize(Theme::scaled(16), Theme::scaled(16));
    icon_->setAlignment(Qt::AlignCenter);
    icon_->setPixmap(pictura::icon(QStringLiteral("app"))
                         .pixmap(Theme::scaled(16), Theme::scaled(16)));
    headerLayout->addWidget(icon_);
    title_ = new DocumentWindowTitle(header_);
    headerLayout->addWidget(title_, 1);
    minimize_ = makeHeaderButton(QStringLiteral("documentFloatMinimize"),
                                 QStringLiteral("window.minimize"), tr("Minimize"), header_);
    connect(minimize_, &QToolButton::clicked, this, [this]() {
        // Minimize to the taskbar, where the desktop shows this window as its
        // own object. A child overlay (tests) has no taskbar, so it hides.
        if (isWindow()) {
            showMinimized();
        } else {
            hide();
        }
    });
    headerLayout->addWidget(minimize_);
    maximize_ = makeHeaderButton(QStringLiteral("documentFloatMaximize"),
                                 QStringLiteral("window.maximize"), tr("Maximize"), header_);
    connect(maximize_, &QToolButton::clicked, this, [this]() { setMaximized(!maximized_); });
    headerLayout->addWidget(maximize_);
    auto* close = new TabCloseButton(header_);
    close->setObjectName(QStringLiteral("documentFloatClose"));
    close_ = close;
    // The frame closes the window on the next event-loop turn, so the button's
    // own click handler has returned before the float goes away.
    connect(close, &TabCloseButton::closeRequested, this, [this]() {
        if (onCloseRequested) {
            onCloseRequested();
        }
    });
    headerLayout->addWidget(close);
    layout->addWidget(header_);

    tabs_ = new DocumentFloatTabs(this);
    tabs_->setObjectName(QStringLiteral("documentFloatTabs"));
    tabs_->setProperty("picturaUserLabel", true);
    tabs_->setDocumentMode(true);
    tabs_->setMovable(false);
    tabs_->setTabsClosable(true);
    tabs_->setTabBarAutoHide(true);
    layout->addWidget(tabs_, 1);
    connect(tabs_, &QTabWidget::currentChanged, this, [this](int index) {
        if (DocWindow* window = windows_.value(index)) {
            if (onTabActivated) {
                onTabActivated(window);
            }
        }
    });
    connect(tabs_->tabBar(), &QTabBar::tabCloseRequested, this, [this](int index) {
        if (DocWindow* window = windows_.value(index)) {
            if (onTabCloseRequested) {
                onTabCloseRequested(window);
            }
        }
    });

    statusBar_ = new QWidget(this);
    statusBar_->setObjectName(QStringLiteral("documentFloatStatusBar"));
    statusBar_->setFixedHeight(Theme::scaled(24));
    auto* statusLayout = new QHBoxLayout(statusBar_);
    // Keep the readouts clear of the corner grip.
    statusLayout->setContentsMargins(6, 0, kGripSize + 2, 0);
    statusLayout->setSpacing(8);
    NumericFieldConfig zoomConfig;
    zoomConfig.minimum = 1;
    zoomConfig.maximum = 3200;
    zoomConfig.decimals = 0;
    zoomConfig.suffix = QStringLiteral("%");
    zoomConfig.namePrefix = QStringLiteral("documentFloatZoom");
    zoomConfig.objectName = QStringLiteral("documentFloatZoomField");
    zoom_ = new NumericField(QString(), zoomConfig, statusBar_);
    zoom_->setFixedHeight(Theme::scaled(20));
    zoom_->setSizePolicy(QSizePolicy::Fixed, QSizePolicy::Preferred);
    statusLayout->addWidget(zoom_);
    auto* separator = new QLabel(QStringLiteral("|"), statusBar_);
    separator->setObjectName(QStringLiteral("documentFloatStatusSeparator"));
    separator->setTextFormat(Qt::PlainText);
    statusLayout->addWidget(separator);
    docSizes_ = new QLabel(statusBar_);
    docSizes_->setObjectName(QStringLiteral("documentFloatDocSizes"));
    docSizes_->setTextFormat(Qt::PlainText);
    statusLayout->addWidget(docSizes_, 1);
    statusOptions_ = new QToolButton(statusBar_);
    statusOptions_->setObjectName(QStringLiteral("documentFloatStatusOptions"));
    statusOptions_->setArrowType(Qt::DownArrow);
    statusOptions_->setPopupMode(QToolButton::InstantPopup);
    statusOptions_->setFixedSize(Theme::scaled(18), Theme::scaled(18));
    statusOptions_->setAutoRaise(true);
    statusOptions_->setToolTip(tr("Status Bar Readout"));
    readoutMenu_ = new QMenu(statusOptions_);
    auto* readoutGroup = new QActionGroup(readoutMenu_);
    for (const auto& entry : statusReadoutMenuEntries(edition_is_extended())) {
        const QString& key = entry.first;
        QAction* action = readoutMenu_->addAction(entry.second);
        action->setCheckable(true);
        action->setData(key);
        action->setChecked(key == readoutKey_);
        readoutGroup->addAction(action);
    }
    connect(readoutGroup, &QActionGroup::triggered, this, [this](QAction* action) {
        setReadout(action->data().toString());
    });
    statusOptions_->setMenu(readoutMenu_);
    statusLayout->addWidget(statusOptions_);
    readoutTimer_ = new QTimer(this);
    readoutTimer_->setInterval(2000);
    connect(readoutTimer_, &QTimer::timeout, this, [this]() {
        if (onReadoutChanged) {
            onReadoutChanged();
        }
    });
    layout->addWidget(statusBar_);
    connect(zoom_, &NumericField::valueCommitted, this, [this](double percent) {
        if (onZoomCommitted) {
            onZoomCommitted(percent);
        }
    });

    grip_ = new DocumentFloatGrip(this);
}

void DocumentFloatWindow::addPage(DocWindow* window, QWidget* page, const QString& label)
{
    if (!window || !page || pages_.contains(window)) {
        return;
    }
    pages_.insert(window, page);
    windows_.append(window);
    {
        const QSignalBlocker blocker(tabs_);
        tabs_->addTab(page, label);
    }
    page->show();
    grip_->raise();
}

void DocumentFloatWindow::removePage(DocWindow* window)
{
    QWidget* page = pages_.take(window);
    windows_.removeOne(window);
    if (page) {
        const int index = tabs_->indexOf(page);
        if (index >= 0) {
            const QSignalBlocker blocker(tabs_);
            tabs_->removeTab(index);
        }
    }
    if (windows_.isEmpty()) {
        setLabel(QString(), false);
        setStatusReadouts(0, QString());
    } else if (onTabActivated) {
        // The tab that is now current takes over the header and status bar.
        onTabActivated(activeWindow());
    }
}

QWidget* DocumentFloatWindow::takePage(DocWindow* window)
{
    QWidget* page = pages_.value(window);
    if (!page) {
        return nullptr;
    }
    const int index = tabs_->indexOf(page);
    if (index >= 0) {
        const QSignalBlocker blocker(tabs_);
        tabs_->removeTab(index);
    }
    pages_.remove(window);
    windows_.removeOne(window);
    return page;
}

void DocumentFloatWindow::insertPage(DocWindow* window, QWidget* page, int index,
                                     const QString& label)
{
    if (!window || !page || pages_.contains(window)) {
        return;
    }
    pages_.insert(window, page);
    windows_.insert(qBound(0, index, windows_.size()), window);
    {
        const QSignalBlocker blocker(tabs_);
        tabs_->insertTab(qBound(0, index, tabs_->count()), page, label);
    }
    page->show();
    setActiveWindow(window);
    grip_->raise();
}

int DocumentFloatWindow::indexOfWindow(const DocWindow* window) const
{
    return windows_.indexOf(const_cast<DocWindow*>(window));
}

QWidget* DocumentFloatWindow::page() const
{
    return tabs_->currentWidget();
}

DocWindow* DocumentFloatWindow::activeWindow() const
{
    return windows_.value(tabs_->currentIndex());
}

void DocumentFloatWindow::setActiveWindow(DocWindow* window)
{
    const int index = windows_.indexOf(window);
    if (index >= 0 && tabs_->currentIndex() != index) {
        tabs_->setCurrentIndex(index);
    }
}

void DocumentFloatWindow::setPageLabel(const DocWindow* window, const QString& label, bool dirty)
{
    QWidget* page = pages_.value(const_cast<DocWindow*>(window));
    if (!page) {
        return;
    }
    const int index = tabs_->indexOf(page);
    if (index >= 0) {
        tabs_->setTabText(index, label + (dirty ? QStringLiteral(" *") : QString()));
        tabs_->setTabToolTip(index, label);
    }
    if (activeWindow() == window) {
        setLabel(label, dirty);
    }
}

void DocumentFloatWindow::setLabel(const QString& label, bool dirty)
{
    title_->setFullText(label, dirty);
    setWindowTitle(label + (dirty ? QStringLiteral(" *") : QString()));
}

void DocumentFloatWindow::setDocumentFocus(bool focused)
{
    setDocumentFocusStyle(title_, focused);
    setDocumentFocusStyle(tabs_->tabBar(), focused);
}

QWidget* DocumentFloatWindow::headerIcon() const
{
    return icon_;
}

QWidget* DocumentFloatWindow::headerTitle() const
{
    return title_;
}

QTabBar* DocumentFloatWindow::tabBar() const
{
    return tabs_->tabBar();
}

QString DocumentFloatWindow::headerText() const
{
    return title_->fullText();
}

QAbstractButton* DocumentFloatWindow::closeButton() const
{
    return close_;
}

QAbstractButton* DocumentFloatWindow::minimizeButton() const
{
    return minimize_;
}

QAbstractButton* DocumentFloatWindow::maximizeButton() const
{
    return maximize_;
}

QWidget* DocumentFloatWindow::zoomField() const
{
    return zoom_;
}

QWidget* DocumentFloatWindow::docSizesLabel() const
{
    return docSizes_;
}

QToolButton* DocumentFloatWindow::statusOptionsButton() const
{
    return statusOptions_;
}

QMenu* DocumentFloatWindow::readoutMenu() const
{
    return readoutMenu_;
}

bool DocumentFloatWindow::setReadout(const QString& key)
{
    if (!readoutMenu_) {
        return false;
    }
    QAction* found = nullptr;
    for (QAction* action : readoutMenu_->actions()) {
        if (action->data().toString() == key) {
            found = action;
            break;
        }
    }
    if (!found) {
        return false;
    }
    if (readoutKey_ == key) {
        return true;
    }
    readoutKey_ = key;
    found->setChecked(true);
    if (statusReadoutIsLive(key)) {
        readoutTimer_->start();
    } else {
        readoutTimer_->stop();
    }
    if (onReadoutChanged) {
        onReadoutChanged();
    }
    return true;
}

void DocumentFloatWindow::setStatusReadouts(int zoomPercent, const QString& readout)
{
    if (zoom_) {
        zoom_->setValue(zoomPercent);
    }
    if (docSizes_) {
        docSizes_->setText(readout);
    }
}

void DocumentFloatWindow::setMaximized(bool maximized)
{
    if (maximized_ == maximized) {
        return;
    }
    if (maximized) {
        restoreGeometry_ = globalGeometry();
        maximized_ = true;
        grip_->hide();
        // Full size above the application: the screen's available area for a
        // top-level window, the host's rect for the child-overlay test mode.
        const QRect bounds = floatBounds(this);
        if (bounds.isValid()) {
            setGlobalGeometry(bounds);
        }
    } else {
        maximized_ = false;
        grip_->show();
        setGlobalGeometry(restoreGeometry_);
    }
    updateWindowButtons();
}

void DocumentFloatWindow::updateWindowButtons()
{
    if (maximize_) {
        maximize_->setIcon(pictura::icon(maximized_ ? QStringLiteral("window.restore")
                                                     : QStringLiteral("window.maximize")));
        maximize_->setToolTip(maximized_ ? tr("Restore") : tr("Maximize"));
    }
}

QRect DocumentFloatWindow::globalGeometry() const
{
    if (isWindow()) {
        return geometry();
    }
    return QRect(mapToGlobal(QPoint(0, 0)), size());
}

void DocumentFloatWindow::setGlobalGeometry(const QRect& geometry)
{
    resize(geometry.size().expandedTo(minimumSize()));
    if (isWindow() || !parentWidget()) {
        move(geometry.topLeft());
    } else {
        move(parentWidget()->mapFromGlobal(geometry.topLeft()));
    }
}

void DocumentFloatWindow::beginDrag(const QPoint& globalPos)
{
    // A maximized window stays in the document area; restore it to move it.
    if (maximized_) {
        return;
    }
    dragging_ = true;
    dragMoved_ = false;
    dragStart_ = globalPos;
    grabOffset_ = globalPos - globalGeometry().topLeft();
}

void DocumentFloatWindow::dragTo(const QPoint& globalPos)
{
    if (!dragging_) {
        return;
    }
    if (!dragMoved_
        && (globalPos - dragStart_).manhattanLength() < QApplication::startDragDistance()) {
        return;
    }
    if (!dragMoved_ && isWindow() && movesByWindowDrag()) {
        // The platform drag owns the pointer from here, so no motion or
        // release reaches this drag again.
        dragging_ = false;
        if (onWindowDragRequested) {
            onWindowDragRequested(grabOffset_);
        }
        return;
    }
    dragMoved_ = true;
    const QPoint topLeft = globalPos - grabOffset_;
    if (isWindow() || !parentWidget()) {
        move(topLeft);
    } else {
        // A child overlay stays inside the frame, so its header is never lost.
        QWidget* host = parentWidget();
        const QPoint local = host->mapFromGlobal(topLeft);
        const int maxX = qMax(0, host->width() - width());
        const int maxY = qMax(0, host->height() - height());
        move(qBound(0, local.x(), maxX), qBound(0, local.y(), maxY));
    }
    if (onDragMoved) {
        onDragMoved(globalPos);
    }
}

void DocumentFloatWindow::endDrag(const QPoint& globalPos)
{
    if (!dragging_) {
        return;
    }
    dragging_ = false;
    if (dragMoved_ && onDragReleased) {
        onDragReleased(globalPos);
    }
    dragMoved_ = false;
}

bool DocumentFloatWindow::movesByWindowDrag()
{
    return gWindowDragForTest
           || QGuiApplication::platformName().startsWith(QStringLiteral("wayland"),
                                                         Qt::CaseInsensitive);
}

void DocumentFloatWindow::setWindowDragForTest(bool on)
{
    gWindowDragForTest = on;
}

bool DocumentFloatWindow::event(QEvent* event)
{
    // The frame's window shortcuts miss while this top-level window is active
    // (#1900). An override no child claimed bubbles up here: fire the frame's
    // shortcut now, as Qt's shortcut map would, and swallow the key press that
    // follows, so a focused widget cannot also take it (Tab would move focus).
    if (event->type() == QEvent::ShortcutOverride && isWindow() && parentWidget()) {
        auto* key = static_cast<QKeyEvent*>(event);
        releaseClaimedKey();
        const FrameShortcuts found = frameShortcutsFor(parentWidget(), key);
        if (found.count() > 0) {
            claimedKey_ = key->keyCombination();
            qApp->installEventFilter(this);
            key->accept();
            // The shortcut may close or dock this float: nothing after it
            // touches `this`.
            fireFrameShortcut(found, key->isAutoRepeat());
            return true;
        }
    }
    if (event->type() == QEvent::WindowActivate && isWindow() && onActivated) {
        onActivated();
    }
    if (event->type() == QEvent::Show && isWindow()
        && (native_window::available() || native_window_x11::available())) {
        // The show event precedes the native order-in; attach once it is done.
        QTimer::singleShot(0, this, [this] {
            if (!isVisible()) {
                return;
            }
            if (native_window::available()) {
                native_window::attachAsNormalChild(this, parentWidget());
            }
            if (native_window_x11::available()) {
                native_window_x11::attachTransientFor(this, parentWidget());
            }
        });
    }
    return QWidget::event(event);
}

void DocumentFloatWindow::keyPressEvent(QKeyEvent* event)
{
    // A key event stops at a window boundary. A top-level float hands the keys
    // its children left unhandled to the frame, whose own key handling (Space
    // pan, Enter, the crop and nudge keys) then sees them as it does from a
    // tab. A child overlay's keys reach the frame by plain propagation.
    if (isWindow() && parentWidget()) {
        if (claimedKey_ == event->keyCombination()) {
            releaseClaimedKey();
            event->accept();
            return;
        }
        QCoreApplication::sendEvent(parentWidget(), event);
        return;
    }
    QWidget::keyPressEvent(event);
}

bool DocumentFloatWindow::eventFilter(QObject* watched, QEvent* event)
{
    // Installed on the application only while a claimed key's press is due.
    // The press goes to whichever widget has focus when it is delivered, which
    // may be outside this float when the shortcut moved focus, so it is
    // swallowed wherever it goes. The claim ends with the key's release, or
    // with another key pressed inside this float.
    if (claimedKey_ && event->type() == QEvent::KeyPress) {
        auto* key = static_cast<QKeyEvent*>(event);
        if (key->keyCombination() == claimedKey_) {
            releaseClaimedKey();
            event->accept();
            return true;
        }
        auto* widget = qobject_cast<QWidget*>(watched);
        if (widget && (widget == this || isAncestorOf(widget))) {
            releaseClaimedKey();
        }
    } else if (claimedKey_ && event->type() == QEvent::KeyRelease
               && static_cast<QKeyEvent*>(event)->key() == claimedKey_->key()) {
        releaseClaimedKey();
    }
    return QWidget::eventFilter(watched, event);
}

void DocumentFloatWindow::releaseClaimedKey()
{
    if (claimedKey_) {
        claimedKey_.reset();
        qApp->removeEventFilter(this);
    }
}

void DocumentFloatWindow::keyReleaseEvent(QKeyEvent* event)
{
    if (isWindow() && parentWidget()) {
        QCoreApplication::sendEvent(parentWidget(), event);
        return;
    }
    QWidget::keyReleaseEvent(event);
}

void DocumentFloatWindow::resizeEvent(QResizeEvent* event)
{
    QWidget::resizeEvent(event);
    grip_->move(width() - grip_->width() - 1, height() - grip_->height() - 1);
    grip_->raise();
}

} // namespace pictura

#include "moc_document_float_window.cpp"
