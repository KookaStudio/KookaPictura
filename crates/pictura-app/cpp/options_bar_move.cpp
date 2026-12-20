// The Move tool's options bar: CS6's six Align and six Distribute buttons.
// Part of OptionsBar; ported from photorust's MainWindow::addMoveOptions.

#include "options_bar.h"
#include <QtCore/QCoreApplication>

#include "icons.h"

#include <QtCore/QSignalBlocker>
#include <QtGui/QAction>
#include <QtGui/QActionGroup>
#include <QtWidgets/QCheckBox>
#include <QtWidgets/QComboBox>
#include <QtWidgets/QHBoxLayout>
#include <QtWidgets/QLabel>
#include <QtWidgets/QMenu>
#include <QtWidgets/QStackedWidget>
#include <QtWidgets/QToolButton>

namespace pictura {

namespace {

// Menu order, which is also the engine's edge index (0 Top ... 5 Right).
constexpr const char* kEdges[] = {"Top",  "VerticalCenter",   "Bottom",
                                  "Left", "HorizontalCenter", "Right"};
constexpr const char* kAlignLabels[] = {
    QT_TRANSLATE_NOOP("PicturaUi", "Align top edges"),
    QT_TRANSLATE_NOOP("PicturaUi", "Align vertical centers"),
    QT_TRANSLATE_NOOP("PicturaUi", "Align bottom edges"),
    QT_TRANSLATE_NOOP("PicturaUi", "Align left edges"),
    QT_TRANSLATE_NOOP("PicturaUi", "Align horizontal centers"),
    QT_TRANSLATE_NOOP("PicturaUi", "Align right edges"),
};
constexpr const char* kDistributeLabels[] = {
    QT_TRANSLATE_NOOP("PicturaUi", "Distribute top edges"),
    QT_TRANSLATE_NOOP("PicturaUi", "Distribute vertical centers"),
    QT_TRANSLATE_NOOP("PicturaUi", "Distribute bottom edges"),
    QT_TRANSLATE_NOOP("PicturaUi", "Distribute left edges"),
    QT_TRANSLATE_NOOP("PicturaUi", "Distribute horizontal centers"),
    QT_TRANSLATE_NOOP("PicturaUi", "Distribute right edges"),
};

} // namespace

void OptionsBar::retranslateUi()
{
    if (!moveAutoSelect_) {
        return;
    }
    const QSignalBlocker blocker(moveAutoSelect_);
    moveAutoSelect_->setItemText(moveAutoSelect_->findData(0),
                                 QCoreApplication::translate("PicturaUi", "Group"));
    moveAutoSelect_->setItemText(moveAutoSelect_->findData(1),
                                 QCoreApplication::translate("PicturaUi", "Layer"));
}

// The Move tool's options bar: Auto-Select, Show Transform Controls, CS6's six
// Align and six Distribute buttons, and a three-dots menu with the same actions
// plus the Align To: Selection/Canvas choice.
QWidget* OptionsBar::buildMovePage(ToolId id)
{
    auto* page = new QWidget(stack_);
    auto* layout = new QHBoxLayout(page);
    layout->setContentsMargins(4, 2, 4, 2);
    layout->addWidget(toolButton(id, page));

    auto* autoSelectOn = new QCheckBox(QCoreApplication::translate("PicturaUi", "Auto-Select"), page);
    autoSelectOn->setObjectName(QStringLiteral("optionsMoveAutoSelectOn"));
    autoSelectOn->setChecked(controller_ && move_->get().autoSelectOn);
    autoSelectOn->setToolTip(QCoreApplication::translate("PicturaUi", "Select the layer under the pointer when the Move "
                                            "tool presses"));
    layout->addWidget(autoSelectOn);

    auto* autoSelect = new QComboBox(page);
    autoSelect->setObjectName(QStringLiteral("optionsMoveAutoSelect"));
    autoSelect->addItem(QString(), 0);
    autoSelect->addItem(QString(), 1);
    moveAutoSelect_ = autoSelect;
    retranslateUi();
    autoSelect->setCurrentIndex(controller_ ? move_->get().autoSelect : 0);
    autoSelect->setEnabled(autoSelectOn->isChecked());
    layout->addWidget(autoSelect);

    auto* transform = new QCheckBox(QCoreApplication::translate("PicturaUi", "Show Transform Controls"), page);
    transform->setObjectName(QStringLiteral("optionsMoveTransform"));
    transform->setChecked(controller_ && move_->get().showTransformControls);
    layout->addWidget(transform);
    // The checkbox drives ToolController::syncTransformControls, which shows the
    // Free Transform box on the active layer (see `tools/move-transform-controls`).

    // The bar aligns against the selection when there is one (CS6's Align
    // Layers To Selection), else the selected layers against each other.
    const auto addRow = [&](bool distribute) {
        for (int edge = 0; edge < 6; ++edge) {
            const QString name = QLatin1String(distribute ? "distribute" : "align")
                + QLatin1String(kEdges[edge]);
            auto* button = new QToolButton(page);
            button->setObjectName(QStringLiteral("options") + name.at(0).toUpper() + name.mid(1));
            button->setIcon(icon(QStringLiteral("layer.") + name));
            button->setIconSize(QSize(16, 16));
            button->setAutoRaise(true);
            button->setEnabled(false);
            const char* label = distribute ? kDistributeLabels[edge] : kAlignLabels[edge];
            button->setToolTip(QCoreApplication::translate("PicturaUi", label));
            connect(button, &QToolButton::clicked, this, [this, distribute, edge]() {
                if (distribute) {
                    emit distributeRequested(edge);
                } else {
                    emit alignRequested(edge);
                }
            });
            (distribute ? distributeButtons_ : alignButtons_).push_back(button);
            layout->addWidget(button);
            // A gap between the vertical three and the horizontal three.
            if (edge == 2) {
                layout->addSpacing(3);
            }
        }
    };
    addRow(false);
    layout->addSpacing(6);
    addRow(true);

    auto* menuButton = new QToolButton(page);
    menuButton->setObjectName(QStringLiteral("optionsMoveMenu"));
    menuButton->setIcon(icon(QStringLiteral("ellipsis")));
    menuButton->setIconSize(QSize(16, 16));
    menuButton->setToolButtonStyle(Qt::ToolButtonIconOnly);
    menuButton->setToolTip(QCoreApplication::translate("PicturaUi", "Align and distribute options"));
    menuButton->setPopupMode(QToolButton::InstantPopup);
    auto* menu = new QMenu(menuButton);
    for (int edge = 0; edge < 6; ++edge) {
        QAction* action = menu->addAction(QCoreApplication::translate("PicturaUi", kAlignLabels[edge]));
        action->setObjectName(QStringLiteral("moveMenuAlign%1").arg(QLatin1String(kEdges[edge])));
        connect(action, &QAction::triggered, this, [this, edge]() { emit alignRequested(edge); });
    }
    menu->addSeparator();
    for (int edge = 0; edge < 6; ++edge) {
        QAction* action = menu->addAction(QCoreApplication::translate("PicturaUi", kDistributeLabels[edge]));
        action->setObjectName(
            QStringLiteral("moveMenuDistribute%1").arg(QLatin1String(kEdges[edge])));
        connect(action, &QAction::triggered, this, [this, edge]() { emit distributeRequested(edge); });
    }
    menu->addSeparator();
    QAction* header = menu->addAction(QCoreApplication::translate("PicturaUi", "Align To:"));
    header->setEnabled(false);
    auto* alignToGroup = new QActionGroup(menu);
    alignToGroup->setExclusive(true);
    QAction* toSelectionAction = menu->addAction(QCoreApplication::translate("PicturaUi", "Selection"));
    toSelectionAction->setObjectName(QStringLiteral("moveMenuAlignToSelection"));
    QAction* toCanvasAction = menu->addAction(QCoreApplication::translate("PicturaUi", "Canvas"));
    toCanvasAction->setObjectName(QStringLiteral("moveMenuAlignToCanvas"));
    for (QAction* action : {toSelectionAction, toCanvasAction}) {
        action->setCheckable(true);
        alignToGroup->addAction(action);
    }
    const int alignTo = controller_ ? move_->get().alignTo : 0;
    toSelectionAction->setChecked(alignTo == 0);
    toCanvasAction->setChecked(alignTo == 1);
    menuButton->setMenu(menu);
    layout->addWidget(menuButton);

    if (controller_) {
        // The box shows Auto-Select as a Ctrl-press would apply it; the stored
        // option ignores the flip, so a click with Ctrl held still toggles it.
        connect(autoSelectOn, &QCheckBox::toggled, this, [this, autoSelect](bool on) {
            autoSelect->setEnabled(on);
            MoveOptions o = move_->get();
            o.autoSelectOn = on != moveCtrlFlip_;
            move_->set(o);
        });
        // ponytail: a Ctrl release while the window is unfocused is never seen,
        // so the box stays flipped until the next Ctrl key event; presses read
        // their own modifiers and stay correct.
        connect(controller_, &ToolController::modifiersChanged, this,
                [this, autoSelectOn, autoSelect](int modifiers) {
                    moveCtrlFlip_ = (modifiers & Qt::ControlModifier) != 0;
                    const bool shown = move_->get().autoSelectOn != moveCtrlFlip_;
                    const QSignalBlocker block(autoSelectOn);
                    autoSelectOn->setChecked(shown);
                    autoSelect->setEnabled(shown);
                });
        connect(autoSelect, &QComboBox::currentIndexChanged, this, [this, autoSelect](int) {
            MoveOptions o = move_->get();
            o.autoSelect = autoSelect->currentIndex();
            move_->set(o);
        });
        connect(transform, &QCheckBox::toggled, this, [this](bool on) {
            MoveOptions o = move_->get();
            o.showTransformControls = on;
            move_->set(o);
        });
        connect(toSelectionAction, &QAction::triggered, this, [this]() {
            MoveOptions o = move_->get();
            o.alignTo = 0;
            move_->set(o);
        });
        connect(toCanvasAction, &QAction::triggered, this, [this]() {
            MoveOptions o = move_->get();
            o.alignTo = 1;
            move_->set(o);
        });
    }

    layout->addStretch(1);
    return page;
}

void OptionsBar::setAlignEnabled(bool align, bool distribute)
{
    for (QToolButton* button : alignButtons_) {
        button->setEnabled(align);
    }
    for (QToolButton* button : distributeButtons_) {
        button->setEnabled(distribute);
    }
}

} // namespace pictura
