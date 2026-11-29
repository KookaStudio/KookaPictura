#include "clone_source_panel.h"

#include "numeric_field.h"

#include "icons.h"
#include "tools.h"
#include "theme.h"

#include <QtCore/QSignalBlocker>
#include <QtCore/QEvent>
#include <QtCore/QTimer>
#include <QtGui/QResizeEvent>
#include <QtWidgets/QButtonGroup>
#include <QtWidgets/QCheckBox>
#include <QtWidgets/QComboBox>
#include <QtWidgets/QFrame>
#include <QtWidgets/QGridLayout>
#include <QtWidgets/QHBoxLayout>
#include <QtWidgets/QLabel>
#include <QtWidgets/QLineEdit>
#include <QtWidgets/QToolButton>
#include <QtWidgets/QScrollArea>
#include <QtWidgets/QStyle>
#include <QtWidgets/QVBoxLayout>


namespace pictura {

namespace {

NumericFieldConfig field(double lo, double hi, int decimals, const QString& suffix,
                         const QString& name)
{
    NumericFieldConfig config;
    config.minimum = lo;
    config.maximum = hi;
    config.decimals = decimals;
    config.step = decimals ? 0.1 : 1.0;
    config.suffix = suffix;
    config.objectName = name;
    return config;
}

QFrame* separator(QWidget* parent)
{
    auto* line = new QFrame(parent);
    line->setFrameShape(QFrame::HLine);
    line->setFrameShadow(QFrame::Sunken);
    return line;
}

QToolButton* toggle(QWidget* parent, const QString& text, const QString& tip, const QString& name)
{
    auto* button = new QToolButton(parent);
    button->setObjectName(name);
    button->setText(text);
    button->setToolTip(tip);
    button->setAccessibleName(tip);
    button->setCheckable(true);
    button->setAutoRaise(true);
    button->setFocusPolicy(Qt::StrongFocus);
    return button;
}

} // namespace

CloneSourcePanel::CloneSourcePanel(QWidget* parent)
    : QWidget(parent)
{
    // The content scrolls, so the panel's size never widens or lengthens the
    // column and groups it shares.
    auto* outer = new QVBoxLayout(this);
    outer->setContentsMargins(0, 0, 0, 0);
    auto* scroll = new QScrollArea(this);
    scroll->setObjectName(QStringLiteral("cloneSourceScroll"));
    scroll->viewport()->setObjectName(QStringLiteral("cloneSourceViewport"));
    scroll->setWidgetResizable(true);
    scroll->setFrameShape(QFrame::NoFrame);
    auto* content = new QWidget(scroll);
    content->setObjectName(QStringLiteral("cloneSourceContent"));
    scroll->setWidget(content);
    outer->addWidget(scroll);
    auto* layout = new QVBoxLayout(content);
    layout->setContentsMargins(Theme::scaled(8), Theme::scaled(8), Theme::scaled(8), Theme::scaled(8));
    layout->setSpacing(Theme::scaled(4));

    slotLayout_ = new QGridLayout();
    auto* group = new QButtonGroup(this);
    group->setExclusive(true);
    for (int i = 0; i < int(slots_.size()); ++i) {
        auto* button = toggle(this, QString::number(i + 1), tr("Clone Source %1").arg(i + 1),
                              QStringLiteral("cloneSourceSlot%1").arg(i + 1));
        button->setIcon(pictura::icon(QStringLiteral("tool.clonestamp")));
        button->setToolButtonStyle(Qt::ToolButtonTextBesideIcon);
        button->setIconSize(QSize(Theme::scaled(14), Theme::scaled(14)));
        group->addButton(button, i);
        slotLayout_->addWidget(button, 0, i);
        slots_[i] = button;
    }
    slots_[0]->setChecked(true);
    slotColumns_ = int(slots_.size());
    layout->addLayout(slotLayout_);
    layout->addWidget(separator(this));

    auto* grid = new QGridLayout();
    layout->addWidget(new QLabel(tr("Offset"), this));
    offsetX_ = new NumericField(tr("X:"), field(-30000, 30000, 0, tr(" px"),
                                                QStringLiteral("cloneSourceOffsetX")),
                                this);
    offsetY_ = new NumericField(tr("Y:"), field(-30000, 30000, 0, tr(" px"),
                                                QStringLiteral("cloneSourceOffsetY")),
                                this);
    layout->addWidget(offsetX_);
    layout->addWidget(offsetY_);
    layout->addWidget(new QLabel(tr("Transform"), this));

    flipH_ = toggle(this, QString(), tr("Flip Horizontal"),
                    QStringLiteral("cloneSourceFlipH"));
    flipV_ = toggle(this, QString(), tr("Flip Vertical"),
                    QStringLiteral("cloneSourceFlipV"));
    width_ = new NumericField(tr("W:"), field(1, 1000, 1, QStringLiteral("%"),
                                              QStringLiteral("cloneSourceWidth")),
                              this);
    height_ = new NumericField(tr("H:"), field(1, 1000, 1, QStringLiteral("%"),
                                               QStringLiteral("cloneSourceHeight")),
                               this);
    link_ = toggle(this, QString(), tr("Maintain Aspect Ratio"),
                   QStringLiteral("cloneSourceLink"));
    flipH_->setIcon(icon(QStringLiteral("image.flipHorizontal")));
    flipV_->setIcon(icon(QStringLiteral("image.flipVertical")));
    link_->setIcon(icon(QStringLiteral("layers.link2")));
    link_->setChecked(true);
    angle_ = new NumericField(tr("∠"), field(-360, 360, 1, QStringLiteral("°"),
                                            QStringLiteral("cloneSourceAngle")),
                              this);
    auto* reset = new QToolButton(this);
    reset->setObjectName(QStringLiteral("cloneSourceReset"));
    reset->setIcon(icon(QStringLiteral("layers.reset")));
    reset->setAccessibleName(tr("Reset Transform"));
    reset->setToolTip(tr("Reset Transform"));
    reset->setAutoRaise(true);
    reset->setFocusPolicy(Qt::StrongFocus);
    grid->addWidget(width_, 0, 0);
    grid->addWidget(flipH_, 0, 1);
    grid->addWidget(link_, 0, 2);
    grid->addWidget(height_, 1, 0);
    grid->addWidget(flipV_, 1, 1);
    grid->addWidget(angle_, 2, 0);
    grid->addWidget(reset, 2, 1);
    layout->addLayout(grid);
    layout->addWidget(separator(this));

    layout->addWidget(new QLabel(tr("Frame"), this));
    frameLayout_ = new QGridLayout();
    frameOffset_ = new NumericField(
        tr("Offset:"), field(-9999, 9999, 0, QString(), QStringLiteral("cloneSourceFrame")),
        this);
    frameOffset_->setEnabled(false);
    frameOffset_->setAccessibleName(tr("Frame Offset"));
    if (auto* editor = frameOffset_->findChild<QLineEdit*>())
        editor->setAccessibleName(tr("Frame Offset"));
    lockFrame_ = new QCheckBox(tr("Lock"), this);
    lockFrame_->setAccessibleName(tr("Lock Frame"));
    lockFrame_->setObjectName(QStringLiteral("cloneSourceLockFrame"));
    lockFrame_->setEnabled(false);
    frameOffset_->setToolTip(tr("Frame Offset (Extended): not implemented yet"));
    lockFrame_->setToolTip(tr("Lock Frame (Extended): not implemented yet"));
    frameLayout_->addWidget(frameOffset_, 0, 0);
    frameLayout_->addWidget(lockFrame_, 1, 0);
    layout->addLayout(frameLayout_);
    layout->addWidget(separator(this));

    layout->addWidget(new QLabel(tr("Overlay"), this));
    overlayLayout_ = new QGridLayout();
    auto overlayCheck = [&](const QString& text, const QString& name, int row, int col) {
        auto* check = new QCheckBox(text, this);
        check->setObjectName(name);
        overlayLayout_->addWidget(check, row, col);
        return check;
    };
    overlayShow_ = overlayCheck(tr("Show Overlay"), QStringLiteral("cloneSourceShowOverlay"), 0, 0);
    overlayClipped_ = overlayCheck(tr("Clipped"), QStringLiteral("cloneSourceClipped"), 1, 0);
    overlayOpacity_ = new NumericField(tr("Opacity:"), field(0, 100, 0, QStringLiteral("%"),
                                     QStringLiteral("cloneSourceOverlayOpacity")), this);
    overlayLayout_->addWidget(overlayOpacity_, 2, 0);
    overlayAutoHide_ = overlayCheck(tr("Auto Hide"), QStringLiteral("cloneSourceAutoHide"), 3, 0);
    overlayMode_ = new QComboBox(this);
    overlayMode_->setObjectName(QStringLiteral("cloneSourceOverlayMode"));
    overlayMode_->addItems({tr("Normal"), tr("Darken"), tr("Lighten"), tr("Difference")});
    overlayLayout_->addWidget(overlayMode_, 4, 0);
    overlayInvert_ = overlayCheck(tr("Invert"), QStringLiteral("cloneSourceInvert"), 5, 0);
    connect(overlayShow_, &QCheckBox::toggled, this, [this](bool v) { editSlot([v](CloneSource& s) { s.overlayShow = v; }); });
    connect(overlayAutoHide_, &QCheckBox::toggled, this, [this](bool v) { editSlot([v](CloneSource& s) { s.overlayAutoHide = v; }); });
    connect(overlayClipped_, &QCheckBox::toggled, this, [this](bool v) { editSlot([v](CloneSource& s) { s.overlayClipped = v; }); });
    connect(overlayInvert_, &QCheckBox::toggled, this, [this](bool v) { editSlot([v](CloneSource& s) { s.overlayInvert = v; }); });
    connect(overlayOpacity_, &NumericField::valueChanged, this, [this](double v) { editSlot([v](CloneSource& s) { s.overlayOpacity = qRound(v); }); });
    connect(overlayMode_, &QComboBox::currentIndexChanged, this, [this](int v) { editSlot([v](CloneSource& s) { s.overlayMode = v; }); });
    layout->addLayout(overlayLayout_);
    layout->addStretch(1);

    reflowGroups();
    QTimer::singleShot(0, this, [this] { reflowGroups(); });

    connect(group, &QButtonGroup::idClicked, this, [this](int id) {
        if (clone_) {
            clone_->setSlot(id);
        }
    });
    // Offset is shown as destination minus source, the engine keeps the other
    // way round; typing it pins the next stroke's anchor to the source plus it.
    auto setOffset = [this] {
        const QPoint shown(qRound(offsetX_->value()), qRound(offsetY_->value()));
        editSlot([shown](CloneSource& s) {
            s.offset = -shown;
            s.anchor = s.source + shown;
            s.hasOffset = true;
        });
    };
    connect(offsetX_, &NumericField::valueChanged, this, setOffset);
    connect(offsetY_, &NumericField::valueChanged, this, setOffset);
    connect(width_, &NumericField::valueChanged, this, [this](double v) {
        const bool linked = link_->isChecked();
        editSlot([v, linked](CloneSource& s) {
            s.width = v;
            if (linked) {
                s.height = v;
            }
        });
    });
    connect(height_, &NumericField::valueChanged, this, [this](double v) {
        const bool linked = link_->isChecked();
        editSlot([v, linked](CloneSource& s) {
            s.height = v;
            if (linked) {
                s.width = v;
            }
        });
    });
    connect(angle_, &NumericField::valueChanged, this,
            [this](double v) { editSlot([v](CloneSource& s) { s.angle = v; }); });
    connect(flipH_, &QToolButton::toggled, this,
            [this](bool on) { editSlot([on](CloneSource& s) { s.flipH = on; }); });
    connect(flipV_, &QToolButton::toggled, this,
            [this](bool on) { editSlot([on](CloneSource& s) { s.flipV = on; }); });
    connect(reset, &QToolButton::clicked, this, [this] {
        editSlot([](CloneSource& s) {
            s.width = 100.0;
            s.height = 100.0;
            s.angle = 0.0;
            s.flipH = false;
            s.flipV = false;
        });
    });
}

void CloneSourcePanel::resizeEvent(QResizeEvent* event)
{
    QWidget::resizeEvent(event);
    reflowGroups();
}

void CloneSourcePanel::changeEvent(QEvent* event)
{
    QWidget::changeEvent(event);
    if (event->type() == QEvent::FontChange || event->type() == QEvent::StyleChange) {
        reflowGroups();
        QTimer::singleShot(0, this, [this] { reflowGroups(); });
    }
}

void CloneSourcePanel::reflowGroups()
{
    if (!slotLayout_ || !frameLayout_ || !overlayLayout_ || !overlayMode_ || !lockFrame_)
        return;
    const int frameSpacing = qMax(0, frameLayout_->horizontalSpacing());
    const int overlaySpacing = qMax(0, overlayLayout_->horizontalSpacing());
    const int frameWidth = frameOffset_->minimumSizeHint().width()
                           + lockFrame_->minimumSizeHint().width() + frameSpacing;
    const int overlayLeft = qMax(overlayShow_->minimumSizeHint().width(),
                                 qMax(overlayOpacity_->minimumSizeHint().width(),
                                      overlayMode_->minimumSizeHint().width()));
    const int overlayRight = qMax(overlayClipped_->minimumSizeHint().width(),
                                  qMax(overlayAutoHide_->minimumSizeHint().width(),
                                       overlayInvert_->minimumSizeHint().width()));
    const int overlayWidth = overlayLeft + overlayRight + overlaySpacing;
    const int available = width() - Theme::scaled(16) - style()->pixelMetric(QStyle::PM_ScrollBarExtent);
    int slotWidth = 0;
    for (const auto* button : slots_)
        slotWidth = qMax(slotWidth, button->minimumSizeHint().width());
    const int slotSpacing = qMax(0, slotLayout_->horizontalSpacing());
    const int columns = qBound(1, (available + slotSpacing) / qMax(1, slotWidth + slotSpacing),
                               int(slots_.size()));
    if (columns != slotColumns_) {
        slotColumns_ = columns;
        for (auto* button : slots_)
            slotLayout_->removeWidget(button);
        for (int i = 0; i < int(slots_.size()); ++i)
            slotLayout_->addWidget(slots_[i], i / columns, i % columns);
    }
    const bool compactFrame = available >= frameWidth;
    const bool compactOverlay = available >= overlayWidth;
    if (compactFrame != frameCompact_) {
        frameCompact_ = compactFrame;
        frameLayout_->removeWidget(frameOffset_);
        frameLayout_->removeWidget(lockFrame_);
        frameLayout_->addWidget(frameOffset_, 0, 0);
        frameLayout_->addWidget(lockFrame_, compactFrame ? 0 : 1, compactFrame ? 1 : 0);
    }
    if (compactOverlay != overlayCompact_) {
        overlayCompact_ = compactOverlay;
        overlayLayout_->removeWidget(overlayShow_);
        overlayLayout_->removeWidget(overlayClipped_);
        overlayLayout_->removeWidget(overlayOpacity_);
        overlayLayout_->removeWidget(overlayAutoHide_);
        overlayLayout_->removeWidget(overlayMode_);
        overlayLayout_->removeWidget(overlayInvert_);
        overlayLayout_->addWidget(overlayShow_, 0, 0);
        overlayLayout_->addWidget(overlayClipped_, compactOverlay ? 0 : 1, compactOverlay ? 1 : 0);
        overlayLayout_->addWidget(overlayOpacity_, compactOverlay ? 1 : 2, 0);
        overlayLayout_->addWidget(overlayAutoHide_, compactOverlay ? 1 : 3, compactOverlay ? 1 : 0);
        overlayLayout_->addWidget(overlayMode_, compactOverlay ? 2 : 4, 0);
        overlayLayout_->addWidget(overlayInvert_, compactOverlay ? 2 : 5, compactOverlay ? 1 : 0);
    }
}

void CloneSourcePanel::setController(ToolController* controller)
{
    controller_ = controller;
    clone_ = controller ? controller->optionsFor<CloneSourceOptions>(ToolId::CloneStamp) : nullptr;
    if (controller_) {
        connect(controller_, &ToolController::cloneSourceChanged, this, [this] { refresh(); });
    }
    refresh();
}

void CloneSourcePanel::editSlot(const std::function<void(CloneSource&)>& edit)
{
    if (!clone_) {
        return;
    }
    CloneSource slot = clone_->active();
    edit(slot);
    clone_->setActive(slot);
}

void CloneSourcePanel::refresh()
{
    if (!clone_) {
        return;
    }
    const CloneSource s = clone_->active();
    const QSignalBlocker bShow(overlayShow_), bHide(overlayAutoHide_), bClip(overlayClipped_);
    const QSignalBlocker bInvert(overlayInvert_), bOpacity(overlayOpacity_), bMode(overlayMode_);
    overlayShow_->setChecked(s.overlayShow);
    overlayAutoHide_->setChecked(s.overlayAutoHide);
    overlayClipped_->setChecked(s.overlayClipped);
    overlayInvert_->setChecked(s.overlayInvert);
    overlayOpacity_->setValue(s.overlayOpacity);
    overlayMode_->setCurrentIndex(s.overlayMode);
    for (int i = 0; i < int(slots_.size()); ++i) {
        slots_[i]->setChecked(i == clone_->slot());
    }
    const QPoint shown = s.hasOffset ? -s.offset : QPoint();
    offsetX_->setValue(shown.x());
    offsetY_->setValue(shown.y());
    // An offset needs a source point to measure from.
    offsetX_->setEnabled(s.hasSource);
    offsetY_->setEnabled(s.hasSource);
    width_->setValue(s.width);
    height_->setValue(s.height);
    angle_->setValue(s.angle);
    const QSignalBlocker bh(flipH_);
    const QSignalBlocker bv(flipV_);
    flipH_->setChecked(s.flipH);
    flipV_->setChecked(s.flipV);
}

} // namespace pictura

#include "moc_clone_source_panel.cpp"
