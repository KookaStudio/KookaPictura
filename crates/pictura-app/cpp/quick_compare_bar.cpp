#include "quick_compare_bar.h"

#include "icons.h"

#include <QtCore/QCoreApplication>
#include <QtCore/QSignalBlocker>
#include <QtGui/QAction>
#include <QtGui/QMouseEvent>
#include <QtGui/QPainter>
#include <QtWidgets/QComboBox>
#include <QtWidgets/QHBoxLayout>
#include <QtWidgets/QLabel>
#include <QtWidgets/QMenu>
#include <QtWidgets/QPushButton>
#include <QtWidgets/QToolButton>

#include <algorithm>

namespace pictura {
namespace {
    constexpr int kBottomGap = 12;

    // Two columns of dots: the handle that drags the bar.
    class Grip final : public QWidget {
    public:
        explicit Grip(QWidget* parent)
            : QWidget(parent)
        {
            setFixedSize(10, 20);
            setCursor(pictura::cursor(Qt::SizeAllCursor));
        }

    protected:
        void paintEvent(QPaintEvent*) override
        {
            QPainter p(this);
            p.setRenderHint(QPainter::Antialiasing, true);
            p.setPen(Qt::NoPen);
            p.setBrush(palette().color(QPalette::WindowText));
            for (int row = 0; row < 3; ++row) {
                for (int col = 0; col < 2; ++col) {
                    p.drawEllipse(QPointF(3.0 + col * 4.0, 5.0 + row * 5.0), 1.2, 1.2);
                }
            }
        }
    };
} // namespace

QComboBox* makeQuickCompareModeCombo(QWidget* parent)
{
    auto* combo = new QComboBox(parent);
    combo->addItem(QCoreApplication::translate("QuickCompareBar", "Left/Right Split View"));
    combo->addItem(QCoreApplication::translate("QuickCompareBar", "Top/Bottom Split View"));
    combo->addItem(QCoreApplication::translate("QuickCompareBar", "Single View"));
    return combo;
}

QuickCompareBar::QuickCompareBar(QWidget* canvas)
    : QFrame(canvas)
{
    setObjectName(QStringLiteral("quickCompareBar"));
    setFrameShape(QFrame::StyledPanel);
    setAutoFillBackground(true);
    setCursor(pictura::cursor(Qt::ArrowCursor));
    auto* row = new QHBoxLayout(this);
    row->setContentsMargins(6, 4, 6, 4);
    row->setSpacing(8);

    grip_ = new Grip(this);
    grip_->setObjectName(QStringLiteral("quickCompareBarGrip"));
    grip_->installEventFilter(this);
    row->addWidget(grip_);
    row->addWidget(new QLabel(tr("Compare"), this));

    mode_ = makeQuickCompareModeCombo(this);
    mode_->setObjectName(QStringLiteral("quickCompareBarMode"));
    connect(mode_, &QComboBox::activated, this, &QuickCompareBar::modeChosen);
    row->addWidget(mode_);

    more_ = new QToolButton(this);
    more_->setObjectName(QStringLiteral("quickCompareBarMore"));
    more_->setText(QStringLiteral("…"));
    more_->setAutoRaise(true);
    more_->setPopupMode(QToolButton::InstantPopup);
    // "…" already says "more"; Qt's drop-down arrow would only crowd it.
    more_->setStyleSheet(QStringLiteral("QToolButton::menu-indicator { image: none; }"));
    auto* menu = new QMenu(more_);
    showToggle_ = menu->addAction(tr("Show After"));
    showToggle_->setObjectName(QStringLiteral("quickCompareShowToggle"));
    connect(showToggle_, &QAction::triggered, this, &QuickCompareBar::showToggleRequested);
    more_->setMenu(menu);
    row->addWidget(more_);

    done_ = new QPushButton(tr("Done"), this);
    done_->setObjectName(QStringLiteral("quickCompareBarDone"));
    connect(done_, &QPushButton::clicked, this, &QuickCompareBar::doneRequested);
    row->addWidget(done_);
    adjustSize();
    hide();
}

void QuickCompareBar::sync(int mode, bool showingAfter)
{
    if (mode_->currentIndex() != mode) {
        mode_->setCurrentIndex(mode);
    }
    const bool single = mode == 2;
    showToggle_->setEnabled(single);
    showToggle_->setText(single && showingAfter ? tr("Show Before") : tr("Show After"));
}

void QuickCompareBar::place()
{
    adjustSize();
    if (!moved_ && parentWidget()) {
        move((parentWidget()->width() - width()) / 2,
             parentWidget()->height() - height() - kBottomGap);
    }
    clampToCanvas();
}

void QuickCompareBar::clampToCanvas()
{
    const QWidget* canvas = parentWidget();
    if (!canvas) {
        return;
    }
    const int x = std::clamp(this->x(), 0, std::max(0, canvas->width() - width()));
    const int y = std::clamp(this->y(), 0, std::max(0, canvas->height() - height()));
    move(x, y);
}

bool QuickCompareBar::eventFilter(QObject* watched, QEvent* event)
{
    if (watched != grip_) {
        return QFrame::eventFilter(watched, event);
    }
    switch (event->type()) {
    case QEvent::MouseButtonPress: {
        auto* mouse = static_cast<QMouseEvent*>(event);
        if (mouse->button() == Qt::LeftButton && parentWidget()) {
            grabbing_ = true;
            grabOffset_ = parentWidget()->mapFromGlobal(mouse->globalPosition().toPoint()) - pos();
            return true;
        }
        break;
    }
    case QEvent::MouseMove:
        if (grabbing_ && parentWidget()) {
            auto* mouse = static_cast<QMouseEvent*>(event);
            move(parentWidget()->mapFromGlobal(mouse->globalPosition().toPoint()) - grabOffset_);
            moved_ = true;
            clampToCanvas();
            return true;
        }
        break;
    case QEvent::MouseButtonRelease:
        if (grabbing_) {
            grabbing_ = false;
            return true;
        }
        break;
    default:
        break;
    }
    return QFrame::eventFilter(watched, event);
}

QuickCompareOptionsPage::QuickCompareOptionsPage(QWidget* parent)
    : QWidget(parent)
{
    setObjectName(QStringLiteral("quickCompareOptions"));
    auto* row = new QHBoxLayout(this);
    row->setContentsMargins(4, 0, 4, 0);
    row->setSpacing(6);
    auto* glyph = new QLabel(this);
    glyph->setPixmap(icon(QStringLiteral("view.quickCompare")).pixmap(18, 18));
    glyph->setToolTip(tr("Quick Compare"));
    row->addWidget(glyph);

    mode_ = makeQuickCompareModeCombo(this);
    mode_->setObjectName(QStringLiteral("quickCompareOptionsMode"));
    connect(mode_, &QComboBox::activated, this, &QuickCompareOptionsPage::modeChosen);
    row->addWidget(mode_);

    const auto navButton = [this, row](const QString& name, const QString& iconId,
                                       const QString& tip) {
        auto* button = new QToolButton(this);
        button->setObjectName(name);
        button->setCheckable(true);
        button->setAutoRaise(true);
        button->setAutoExclusive(true);
        button->setIcon(icon(iconId));
        button->setToolTip(tip);
        row->addWidget(button);
        return button;
    };
    zoom_ = navButton(QStringLiteral("quickCompareZoom"), QStringLiteral("tool.zoom"),
                      tr("Zoom: click to zoom in, Alt-click to zoom out"));
    hand_ = navButton(QStringLiteral("quickCompareHand"), QStringLiteral("tool.hand"),
                      tr("Hand: drag to pan"));
    hand_->setChecked(true);
    connect(zoom_, &QToolButton::toggled, this, [this](bool on) {
        if (on) {
            emit zoomNavigationChosen(true);
        }
    });
    connect(hand_, &QToolButton::toggled, this, [this](bool on) {
        if (on) {
            emit zoomNavigationChosen(false);
        }
    });

    commit_ = new QToolButton(this);
    commit_->setObjectName(QStringLiteral("quickCompareCommit"));
    commit_->setText(QStringLiteral("✓"));
    commit_->setAutoRaise(true);
    commit_->setToolTip(tr("Done"));
    connect(commit_, &QToolButton::clicked, this, &QuickCompareOptionsPage::doneRequested);
    row->addWidget(commit_);
    row->addStretch(1);
}

void QuickCompareOptionsPage::sync(int mode, bool zoomNavigation)
{
    const QSignalBlocker zoomBlock(zoom_);
    const QSignalBlocker handBlock(hand_);
    if (mode_->currentIndex() != mode) {
        mode_->setCurrentIndex(mode);
    }
    (zoomNavigation ? zoom_ : hand_)->setChecked(true);
}

} // namespace pictura

#include "moc_quick_compare_bar.cpp"
