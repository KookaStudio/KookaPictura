#include "document_tabs.h"
#include "document_float_window.h"

#include <QtCore/QEvent>
#include <QtCore/QScopedValueRollback>
#include <QtCore/QSignalBlocker>
#include <QtCore/QTimer>
#include <QtGui/QResizeEvent>
#include <QtWidgets/QScrollArea>
#include <QtWidgets/QScrollBar>
#include <QtWidgets/QStackedWidget>
#include <QtWidgets/QStyle>
#include <QtWidgets/QStyleOptionTab>
#include <QtWidgets/QTabBar>
#include <QtWidgets/QVBoxLayout>

namespace pictura {

class DocumentTabBar : public QTabBar {
public:
    using QTabBar::QTabBar;

    QSize intrinsicSize(int index) const { return QTabBar::tabSizeHint(index); }
    void setInactiveWidth(int width) { inactiveWidth_ = width; }
    void beginPaintCapture() { captured_.fill(QString(), count()); capture_ = true; }
    QString paintedText(int index) const { return captured_.value(index); }

protected:
    QSize tabSizeHint(int index) const override
    {
        QSize size = intrinsicSize(index);
        if (index != currentIndex() && inactiveWidth_ > 0) {
            size.setWidth(qMin(size.width(), inactiveWidth_));
        }
        return size;
    }

    void paintEvent(QPaintEvent* event) override
    {
        QScopedValueRollback<bool> guard(painting_, true);
        QTabBar::paintEvent(event);
    }

    void initStyleOption(QStyleOptionTab* option, int index) const override
    {
        QTabBar::initStyleOption(option, index);
        if (!painting_) return;
        if (!paintTabAsSelected(this, index)) {
            option->state &= ~QStyle::State_Selected;
        }
        QString label = accessibleTabName(index);
        if (index == currentIndex()) {
            label.replace(QLatin1Char('&'), QStringLiteral("&&"));
            option->text = label;
            if (capture_ && index >= 0 && index < captured_.size()) captured_[index] = option->text;
            return;
        }
        QString suffix;
        if (tabData(index).toBool()) {
            const int marker = label.lastIndexOf(QStringLiteral(" *"));
            if (marker >= 0) {
                suffix = label.mid(marker);
                label.truncate(marker);
            }
        }
        const QRect rect = style()->subElementRect(QStyle::SE_TabBarTabText, option, this);
        const int available = qMax(0, rect.width() - option->fontMetrics.horizontalAdvance(suffix));
        option->text = option->fontMetrics.elidedText(label, Qt::ElideRight, available) + suffix;
        option->text.replace(QLatin1Char('&'), QStringLiteral("&&"));
        if (capture_ && index >= 0 && index < captured_.size()) captured_[index] = option->text;
    }

private:
    int inactiveWidth_ = 0;
    bool painting_ = false;
    bool capture_ = false;
    mutable QList<QString> captured_;
};

DocumentTabs::DocumentTabs(QWidget* parent)
    : QWidget(parent)
    , scroll_(new QScrollArea(this))
    , bar_(new DocumentTabBar)
    , stack_(new QStackedWidget(this))
{
    auto* layout = new QVBoxLayout(this);
    layout->setContentsMargins(0, 0, 0, 0);
    layout->setSpacing(0);
    scroll_->setObjectName(QStringLiteral("documentTabScroll"));
    stack_->setObjectName(QStringLiteral("documentPageStack"));
    scroll_->setFrameShape(QFrame::NoFrame);
    scroll_->setFixedHeight(0);
    scroll_->setHorizontalScrollBarPolicy(Qt::ScrollBarAsNeeded);
    scroll_->setVerticalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    scroll_->setWidgetResizable(false);
    scroll_->horizontalScrollBar()->setObjectName(QStringLiteral("documentTabScrollBar"));
    bar_->setUsesScrollButtons(false);
    bar_->setExpanding(false);
    scroll_->setWidget(bar_);
    scroll_->viewport()->installEventFilter(this);
    bar_->installEventFilter(this);
    layout->addWidget(scroll_);
    layout->addWidget(stack_, 1);
    connect(bar_, &QTabBar::currentChanged, this, [this](int index) {
        stack_->setCurrentIndex(index);
        revealPending_ = true;
        scheduleLayout();
        emit currentChanged(index);
    });
    connect(bar_, &QTabBar::tabMoved, this, &DocumentTabs::movePage);
    connect(stack_, &QStackedWidget::widgetRemoved, this, [this](int index) {
        bar_->removeTab(index);
        scheduleLayout();
    });
}

QTabBar* DocumentTabs::tabBar() const { return bar_; }
int DocumentTabs::count() const { return bar_->count(); }
int DocumentTabs::currentIndex() const { return bar_->currentIndex(); }
int DocumentTabs::indexOf(const QWidget* page) const { return stack_->indexOf(page); }
QWidget* DocumentTabs::widget(int index) const { return stack_->widget(index); }
QString DocumentTabs::tabText(int index) const { return bar_->accessibleTabName(index); }

int DocumentTabs::addTab(QWidget* page, const QString& text)
{
    return insertTab(count(), page, text);
}

int DocumentTabs::insertTab(int index, QWidget* page, const QString& text)
{
    const int inserted = stack_->insertWidget(index, page);
    QString escaped = text;
    escaped.replace(QLatin1Char('&'), QStringLiteral("&&"));
    bar_->insertTab(inserted, escaped);
    if (bar_->accessibleTabName(inserted).isEmpty()) {
        bar_->setAccessibleTabName(inserted, text);
    }
    scheduleLayout();
    return inserted;
}

void DocumentTabs::removeTab(int index)
{
    if (QWidget* page = stack_->widget(index)) stack_->removeWidget(page);
}

void DocumentTabs::setCurrentIndex(int index) { bar_->setCurrentIndex(index); }
void DocumentTabs::setTabToolTip(int index, const QString& text) { bar_->setTabToolTip(index, text); }
void DocumentTabs::setTabsClosable(bool value) { bar_->setTabsClosable(value); }
void DocumentTabs::setMovable(bool value) { bar_->setMovable(value); }
void DocumentTabs::setDocumentMode(bool value) { bar_->setDocumentMode(value); }
void DocumentTabs::beginTabPaintCaptureForTest() { bar_->beginPaintCapture(); }
QString DocumentTabs::paintedTabTextForTest(int index) const { return bar_->paintedText(index); }
void DocumentTabs::refreshTabLayout() { scheduleLayout(); }

void DocumentTabs::setTabText(int index, const QString& text)
{
    if (bar_->accessibleTabName(index) != text) {
        bar_->setAccessibleTabName(index, text);
        QString escaped = text;
        escaped.replace(QLatin1Char('&'), QStringLiteral("&&"));
        bar_->setTabText(index, escaped);
        scheduleLayout();
    }
}

void DocumentTabs::movePage(int from, int to)
{
    QWidget* page = stack_->widget(from);
    QWidget* active = stack_->currentWidget();
    if (!page) return;
    const QSignalBlocker blocker(stack_);
    stack_->removeWidget(page);
    stack_->insertWidget(to, page);
    stack_->setCurrentWidget(active);
    scheduleLayout();
}

bool DocumentTabs::eventFilter(QObject* watched, QEvent* event)
{
    if ((watched == scroll_->viewport() && event->type() == QEvent::Resize
         && static_cast<QResizeEvent*>(event)->size().width()
             != static_cast<QResizeEvent*>(event)->oldSize().width())
        || (watched == bar_ && (event->type() == QEvent::FontChange
                                || event->type() == QEvent::StyleChange))) {
        scheduleLayout();
    }
    return QWidget::eventFilter(watched, event);
}

void DocumentTabs::resizeEvent(QResizeEvent* event)
{
    QWidget::resizeEvent(event);
    scheduleLayout();
}

void DocumentTabs::scheduleLayout()
{
    if (layoutPending_) {
        layoutAgain_ = true;
        return;
    }
    QScopedValueRollback<bool> guard(layoutPending_, true);
    for (int pass = 0; pass < 4; ++pass) {
        layoutAgain_ = false;
        layoutTabs();
        if (!layoutAgain_) return;
    }
    QTimer::singleShot(0, this, [this] { scheduleLayout(); });
}

void DocumentTabs::layoutTabs()
{
    const int n = bar_->count();
    if (!n) {
        scroll_->setFixedHeight(0);
        return;
    }
    bar_->setInactiveWidth(0);
    const int current = bar_->currentIndex();
    int total = 0;
    int activeWidth = 0;
    int height = 0;
    for (int i = 0; i < n; ++i) {
        const QSize size = bar_->intrinsicSize(i);
        total += size.width();
        height = qMax(height, size.height());
        if (i == current) activeWidth = size.width();
    }
    const int viewportWidth = scroll_->viewport()->width();
    if (n > 1 && total > viewportWidth) {
        const int share = qMax(72, (viewportWidth - activeWidth) / (n - 1));
        bar_->setInactiveWidth(share);
        total = activeWidth;
        for (int i = 0; i < n; ++i) {
            if (i != current) total += qMin(bar_->intrinsicSize(i).width(), share);
        }
    }
    const int width = qMax(total, viewportWidth);
    const bool overflow = width > viewportWidth;
    const int scrollHeight = overflow ? scroll_->horizontalScrollBar()->sizeHint().height() : 0;
    scroll_->setFixedHeight(height + scrollHeight);
    bar_->resize(width, height);
    layout()->activate();
    bar_->setElideMode(Qt::ElideRight);
    if (revealPending_) {
        revealPending_ = false;
        showCurrentTab();
    }
}

void DocumentTabs::showCurrentTab()
{
    const int current = bar_->currentIndex();
    if (current < 0) return;
    const QRect tab = bar_->tabRect(current);
    const int width = scroll_->viewport()->width();
    QScrollBar* scrollbar = scroll_->horizontalScrollBar();
    const int offset = scrollbar->value();
    if (tab.left() < offset) scrollbar->setValue(tab.left());
    else if (tab.right() >= offset + width) {
        scrollbar->setValue(tab.width() > width ? tab.left() : tab.right() - width + 1);
    }
}

} // namespace pictura

#include "moc_document_tabs.cpp"
