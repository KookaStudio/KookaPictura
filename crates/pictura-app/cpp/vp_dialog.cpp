#include "vp_dialog.h"
#include "filter_workspace_profile.h"
#include <QtCore/QCoreApplication>
#include "dialogs.h"
#include "frame.h"
#include "icons.h"
#include "theme.h"
#include "vp_canvas.h"
#include "vp_options.h"

#include <QtCore/QDebug>
#include <QtCore/QSignalBlocker>
#include <QtCore/QTimer>
#include <QtGui/QAction>
#include <QtGui/QGuiApplication>
#include <QtGui/QKeyEvent>
#include <QtGui/QKeySequence>
#include <QtGui/QScreen>
#include <QtGui/QShortcut>
#include <QtWidgets/QButtonGroup>
#include <QtWidgets/QFrame>
#include <QtWidgets/QHBoxLayout>
#include <QtWidgets/QLineEdit>
#include <QtWidgets/QLabel>
#include <QtWidgets/QMenu>
#include <QtWidgets/QPushButton>
#include <QtWidgets/QSpinBox>
#include <QtWidgets/QToolButton>
#include <QtWidgets/QVBoxLayout>

#include <cmath>
#include <functional>
#include <limits>
#include <utility>

#include "api/engine_bridge.h"
#include "api/filters_bridge.h"

namespace pictura {

namespace {

void reapVpPreview()
{
    const bool mergeDone = VpPreviewMerge::reap();
    const bool workerDone = vp_preview_reap();
    const bool lifecycleDone = vp_lifecycle_reap();
    if (!mergeDone || !workerDone || !lifecycleDone) {
        QTimer::singleShot(16, QCoreApplication::instance(), [] { reapVpPreview(); });
    }
}

struct VpToolInfo {
    VanishingPointDialog::Tool tool;
    const char* icon;
    const char* name;
    const char* help;
    Qt::Key key;
};

const VpToolInfo kTools[] = {
    {VanishingPointDialog::EditPlane, "tool.pathselection", "Edit Plane Tool",
     "Select a plane, drag its corners to reshape it, its edge nodes to resize it, or its inside "
     "to move it. Ctrl-drag an edge node for a related plane.",
     Qt::Key_V},
    {VanishingPointDialog::CreatePlane, "tool.createplane", "Create Plane Tool",
     "Click four corners to define a plane. Ctrl-drag an edge node to tear off a related plane.",
     Qt::Key_C},
    {VanishingPointDialog::Marquee, "tool.marquee", "Marquee Tool",
     "Drag a selection in perspective; double-click to select a plane. Alt-drag to move a copy, "
     "Ctrl-drag to fill it from under the pointer.",
     Qt::Key_M},
    {VanishingPointDialog::Stamp, "tool.clonestamp", "Stamp Tool",
     "Alt-click to set the source, then paint to clone it in perspective.", Qt::Key_S},
    {VanishingPointDialog::Brush, "tool.brush", "Brush Tool",
     "Paint with Brush Color in perspective.", Qt::Key_B},
    {VanishingPointDialog::Transform, "tool.objectscale", "Transform Tool",
     "Drag a corner to scale (Shift keeps the aspect), just past one to rotate, inside to move.",
     Qt::Key_T},
    {VanishingPointDialog::Eyedropper, "tool.eyedropper", "Eyedropper Tool",
     "Click to pick Brush Color from the preview.", Qt::Key_I},
    {VanishingPointDialog::Hand, "tool.hand", "Hand Tool", "Drag to move the view.", Qt::Key_H},
    {VanishingPointDialog::Zoom, "tool.zoom", "Zoom Tool",
     "Click to zoom in; Alt-click to zoom out. Hold X to zoom temporarily.", Qt::Key_Z},
};

} // namespace

VanishingPointDialog::VanishingPointDialog(PictureView* view, const QString& documentName,
                                           QWidget* parent, const QList<double>& initial)
    : QDialog(parent), view_(view), documentName_(documentName)
{
    setObjectName(QStringLiteral("vpDialog"));
    QPalette chrome = palette();
    chrome.setColor(QPalette::Window, Theme::panelColor());
    setPalette(chrome);
    const QColor rule = Theme::shade(Theme::panelColor(), -1);
    setStyleSheet(QStringLiteral(
        "QFrame#vpToolRule { background: %1; border: 0; }"
        "QFrame#vpInfo { border: 1px solid %1; }"
        "QToolButton#vpMenuButton::menu-indicator, QToolButton#vpZoomDrop::menu-indicator "
        "{ image: none; width: 0; }"
        "QToolButton#vpZoomOut, QToolButton#vpZoomIn { border: 1px solid %3; padding: 0; border-radius: 0; }"
        "QLineEdit#vpZoom, QToolButton#vpZoomDrop { background: %2; border-radius: 0; padding: 0; min-height: 0; }"
        "QToolButton#vpZoomDrop:hover, QToolButton#vpZoomIn:hover, QToolButton#vpZoomOut:hover "
        "{ background: %4; }")
        .arg(rule.name(), Theme::tokenColor(QStringLiteral("surface-recessed")).name(),
             Theme::tokenColor(QStringLiteral("border-input")).name(),
             Theme::tokenColor(QStringLiteral("surface-control-hover")).name()));
    openingSettings_ = !initial.isEmpty();
    if (view_ && !openingSettings_) {
        opening_ = vp_begin_start(*view_);
    } else if (view_ && initial.size() == 1 && std::isfinite(initial[0]) &&
               initial[0] >= 1.0 && initial[0] <= std::numeric_limits<int>::max()) {
        opening_ = vp_begin_settings_start(*view_, static_cast<int>(std::lround(initial[0])));
    }
    ownsLifecycle_ = opening_;
    options_ = new VpOptionsBar(this);
    if (auto* frame = qobject_cast<PicturaMainWindow*>(parent)) {
        options_->setColour(frame->foregroundColor());
    }

    // The menu button and the tool options.
    auto* menuButton = new QToolButton(this);
    menuButton->setObjectName(QStringLiteral("vpMenuButton"));
    menuButton->setIcon(icon(QStringLiteral("panel.menu")));
    menuButton->setIconSize(QSize(Theme::scaled(16), Theme::scaled(16)));
    menuButton->setToolTip(QCoreApplication::translate("PicturaUi", "Vanishing Point settings and commands"));
    menuButton->setPopupMode(QToolButton::InstantPopup);
    auto* menu = new QMenu(menuButton);
    menu->setObjectName(QStringLiteral("vpMenu"));
    showEdges_ = menu->addAction(QCoreApplication::translate("PicturaUi", "Show Edges"));
    showEdges_->setObjectName(QStringLiteral("vpShowEdges"));
    showEdges_->setCheckable(true);
    showEdges_->setChecked(true);
    showEdges_->setShortcut(QKeySequence(Qt::CTRL | Qt::Key_H));
    showEdges_->setShortcutContext(Qt::WindowShortcut);
    addAction(showEdges_);
    // CS6 asks for the grid render anew each session.
    renderGrids_ = menu->addAction(QCoreApplication::translate("PicturaUi", "Render Grids To Photoshop"));
    renderGrids_->setObjectName(QStringLiteral("vpRenderGrids"));
    renderGrids_->setCheckable(true);
    menuButton->setMenu(menu);

    auto* ok = new QPushButton(QCoreApplication::translate("PicturaUi", "OK"), this);
    ok->setDefault(true);
    auto* cancel = new QPushButton(QCoreApplication::translate("PicturaUi", "Cancel"), this);
    cancel_ = cancel;
    connect(ok, &QPushButton::clicked, this, &QDialog::accept);
    connect(cancel, &QPushButton::clicked, this, &QDialog::reject);

    auto* options = new QHBoxLayout;
    options->setContentsMargins(Theme::scaled(6), 0, Theme::scaled(6), 0);
    options->addWidget(menuButton);
    options->addSpacing(8);
    options->addWidget(options_, 1);
    options->addWidget(ok);
    options->addWidget(cancel);

    auto* infoStrip = new QFrame(this);
    infoStrip->setObjectName(QStringLiteral("vpInfo"));
    auto* infoLayout = new QHBoxLayout(infoStrip);
    infoLayout->setContentsMargins(Theme::scaled(5), Theme::scaled(3), Theme::scaled(5), Theme::scaled(3));
    auto* infoIcon = new QLabel(infoStrip);
    infoIcon->setPixmap(icon(QStringLiteral("window.panels.info")).pixmap(Theme::scaled(20)));
    infoLayout->addWidget(infoIcon);
    help_ = new QLabel(infoStrip);
    help_->setWordWrap(true);
    infoLayout->addWidget(help_, 1);
    help_->setObjectName(QStringLiteral("vpHelp"));

    // The tool column.
    tools_ = new QButtonGroup(this);
    tools_->setExclusive(true);
    auto* rail = new QWidget(this);
    rail->setObjectName(QStringLiteral("vpToolRail"));
    auto* column = new QVBoxLayout(rail);
    column->setSpacing(Theme::scaled(2));
    column->setContentsMargins(Theme::scaled(5), 0, Theme::scaled(5), 0);
    const int size = Theme::scaled(20);
    const auto slot = [rail, column, size](const QString& name) {
        auto* button = new QToolButton(rail);
        button->setAutoRaise(true);
        button->setFixedSize(Theme::scaled(32), Theme::scaled(28));
        button->setIcon(icon(name));
        button->setIconSize(QSize(size, size));
        column->addWidget(button);
        return button;
    };
    const auto separator = [rail, column] {
        auto* line = new QFrame(rail);
        line->setObjectName(QStringLiteral("vpToolRule"));
        line->setFixedHeight(1);
        column->addWidget(line);
    };
    for (const VpToolInfo& info : kTools) {
        if (info.tool == Marquee || info.tool == Stamp || info.tool == Transform
            || info.tool == Eyedropper || info.tool == Hand) {
            separator();
        }
        if (info.tool == Hand) {
            auto* measure = slot(QStringLiteral("tool.ruler"));
            measure->setObjectName(QStringLiteral("vpMeasure"));
            measure->setToolTip(tr("Measure Tool (Extended only, unavailable)"));
            measure->setEnabled(false);
            separator();
        }
        auto* button = slot(QString::fromLatin1(info.icon));
        button->setObjectName(QStringLiteral("vpTool%1").arg(int(info.tool)));
        button->setCheckable(true);
        button->setToolTip(QStringLiteral("%1 (%2)").arg(QString::fromLatin1(info.name),
                                                         QKeySequence(info.key).toString()));
        tools_->addButton(button, info.tool);
        auto* shortcut = new QShortcut(QKeySequence(info.key), this);
        connect(shortcut, &QShortcut::activated, this, [this, tool = info.tool] { selectTool(tool); });
    }
    column->addStretch(1);

    canvas_ = new VpCanvas(this);
    connect(tools_, &QButtonGroup::idToggled, this, [this](int id, bool on) {
        if (on) {
            toolChanged(id);
        }
    });
    connect(showEdges_, &QAction::toggled, canvas_, &VpCanvas::setShowEdges);

    auto* centre = new QVBoxLayout;
    centre->setSpacing(Theme::scaled(3));
    centre->addLayout(options);
    centre->addWidget(infoStrip);
    centre->addWidget(canvas_, 1);
    centre->addLayout(makeZoomRow());
    auto* outer = new QHBoxLayout(this);
    outer->setContentsMargins(0, Theme::scaled(3), Theme::scaled(3), Theme::scaled(2));
    outer->setSpacing(0);
    outer->addWidget(rail);
    outer->addLayout(centre, 1);

    // The dialog's own undo and redo, pixels included.
    auto shortcut = [this](const QKeySequence& keys, std::function<void()> run) {
        auto* s = new QShortcut(keys, this);
        connect(s, &QShortcut::activated, this, std::move(run));
    };
    shortcut(QKeySequence::Undo, [this] {
        if (vp_undo()) {
            canvas_->refreshAll();
            syncOptions();
        }
    });
    shortcut(QKeySequence(Qt::CTRL | Qt::SHIFT | Qt::Key_Z), [this] {
        if (vp_redo()) {
            canvas_->refreshAll();
            syncOptions();
        }
    });
    shortcut(QKeySequence(Qt::CTRL | Qt::Key_V), [this] { paste(); });
    shortcut(QKeySequence(Qt::CTRL | Qt::Key_D), [this] {
        if (vp_has_float()) {
            beginFloatEdit(FloatEdit::Deselect);
        } else {
            vp_deselect();
            canvas_->refreshAll();
        }
    });
    shortcut(QKeySequence(Qt::CTRL | Qt::Key_T), [this] {
        if (vp_has_float()) {
            selectTool(Transform);
        }
    });
    shortcut(QKeySequence(Qt::Key_BracketLeft), [this] { options_->stepDiameter(tool(), -1); });
    shortcut(QKeySequence(Qt::Key_BracketRight), [this] { options_->stepDiameter(tool(), 1); });

    connect(options_->gridSize(), &QSpinBox::valueChanged, this, [this](int value) {
        vp_set_grid_size(value);
        canvas_->refreshAll();
    });
    connect(options_->angle(), &QSpinBox::valueChanged, this, [this](int value) {
        if (vp_set_angle(value)) {
            canvas_->refreshAll();
        }
    });
    options_->mirrored = [this](bool horizontal) {
        vp_mirror(horizontal);
        canvas_->refreshAll();
    };
    canvas_->floatGestureRequested = [this](const QPointF& point, Qt::KeyboardModifiers mods, bool marquee) {
        return beginFloatEdit(marquee ? FloatEdit::Marquee : FloatEdit::Stroke, point, mods);
    };
    canvas_->floatInputReplayed = [this] {
        if (floatEdit_ == FloatEdit::Marquee || floatEdit_ == FloatEdit::Stroke) {
            floatEdit_ = FloatEdit::None;
            setWorking(false);
        }
    };
    canvas_->planesChanged = [this] { syncOptions(); };
    canvas_->planeCreated = [this] { selectTool(EditPlane); };
    canvas_->zoomChanged = [this] { updateZoomLabel(); };
    canvas_->colourPicked = [this](const QColor& c) { options_->setColour(c); };
    canvas_->notice = [this](const QString& text) { help_->setText(text); };

    selectTool(CreatePlane);
    if (const QScreen* screen = parent ? parent->screen() : QGuiApplication::primaryScreen()) {
        resize(screen->availableGeometry().size() * 0.85);
    }
    syncOptions();
    updateZoomLabel();
    if (opening_) {
        setWorking(true);
        QTimer::singleShot(0, this, [this] { pollLifecycle(); });
    }
}

VanishingPointDialog::~VanishingPointDialog()
{
    finish(false);
}

bool VanishingPointDialog::load(const QList<double>& values)
{
    if (!sessionReady() || values.size() != 1 || !vp_load(static_cast<int>(std::lround(values.at(0))))) {
        return false;
    }
    renderGrids_->setChecked(true);
    canvas_->refreshAll();
    syncOptions();
    selectTool(EditPlane);
    return true;
}

int VanishingPointDialog::tool() const
{
    return tools_->checkedId();
}

void VanishingPointDialog::selectTool(int tool)
{
    if (floatEdit_ != FloatEdit::None) { return; }
    if (QAbstractButton* button = tools_->button(tool)) {
        button->setChecked(true);
    }
}

void VanishingPointDialog::toolChanged(int tool)
{
    if (floatEdit_ != FloatEdit::None) { return; }
    // A floating selection drops when a tool other than Marquee or Transform takes over.
    if (ready_ && tool != Marquee && tool != Transform && vp_has_float()) {
        const FilterWorkspaceStage profile("vp-drop-float", 1);
        if (!beginFloatEdit(FloatEdit::ToolChange)) { reject(); }
        return;
    }
    applyTool(tool);
}

void VanishingPointDialog::applyTool(int tool)
{
    canvas_->setMode(static_cast<VpCanvas::Mode>(tool));
    options_->showFor(tool);
    for (const VpToolInfo& info : kTools) {
        if (info.tool == tool) {
            help_->setText(QString::fromLatin1(info.help));
        }
    }
}

bool VanishingPointDialog::paste()
{
    if (!sessionReady()) { return false; }
    if (auto* frame = qobject_cast<PicturaMainWindow*>(parentWidget())) {
        frame->importSystemClipboard();
    }
    if (vp_has_float()) {
        if (!clipboard_has_contents()) { return applyPasteResult(2); }
        return beginFloatEdit(FloatEdit::Paste);
    }
    return applyPasteResult(vp_paste_clipboard());
}

bool VanishingPointDialog::applyPasteResult(int result, bool refresh)
{
    switch (result) {
    case 0:
        selectTool(Marquee);
        if (refresh) { canvas_->refreshAll(); }
        return true;
    case 1:
        help_->setText(QCoreApplication::translate("PicturaUi", "Create a plane before pasting."));
        return false;
    default:
        help_->setText(QCoreApplication::translate("PicturaUi", "There is nothing on the clipboard to paste."));
        return false;
    }
}

bool VanishingPointDialog::beginFloatEdit(FloatEdit edit, const QPointF& point,
                                           Qt::KeyboardModifiers mods)
{
    // A queued Alt-click can require another composite before replay finishes.
    const bool continuing = edit == FloatEdit::Marquee && floatEdit_ == FloatEdit::Marquee;
    if ((!sessionReady() && !continuing) || !view_) { return false; }
    canvas_->finishDrag();
    auto action = VpFloatEdit::Drop;
    switch (edit) {
    case FloatEdit::Deselect: action = VpFloatEdit::Deselect; break;
    case FloatEdit::Paste: action = VpFloatEdit::Paste; break;
    case FloatEdit::Marquee: action = VpFloatEdit::MarqueePress; break;
    default: break;
    }
    if (!vp_float_edit_start(*view_, action, point.x(), point.y(),
                             mods.testFlag(Qt::AltModifier), mods.testFlag(Qt::ControlModifier))) {
        return false;
    }
    floatEdit_ = edit;
    canvas_->suspendFloatEdit();
    setWorking(true);
    QTimer::singleShot(0, this, [this] { pollLifecycle(); });
    return true;
}

void VanishingPointDialog::completeFloatEdit(int result)
{
    if (floatEdit_ == FloatEdit::Marquee || floatEdit_ == FloatEdit::Stroke) {
        canvas_->completeFloatEdit(result != 0);
        return;
    }
    const FloatEdit edit = std::exchange(floatEdit_, FloatEdit::None);
    if (edit == FloatEdit::ToolChange) { applyTool(tool()); }
    if (edit == FloatEdit::Paste) { applyPasteResult(result, false); }
    canvas_->completeFloatEdit(false);
    setWorking(false);
}

void VanishingPointDialog::syncOptions()
{
    const bool active = ready_ && vp_active() >= 0;
    QSpinBox* gridSize = options_->gridSize();
    QSpinBox* angle = options_->angle();
    {
        const QSignalBlocker block(gridSize);
        gridSize->setValue(static_cast<int>(std::lround(vp_grid_size())));
    }
    gridSize->setEnabled(active);
    {
        const QSignalBlocker block(angle);
        angle->setValue(static_cast<int>(std::lround(vp_angle())));
    }
    // A root plane has no angle, and a plane with related planes keeps its own.
    angle->setEnabled(active && vp_angle_editable());
}

QHBoxLayout* VanishingPointDialog::makeZoomRow()
{
    auto* row = new QHBoxLayout;
    row->setSpacing(0);
    const int height = Theme::scaled(19);
    auto* zoomOut = new QToolButton(this);
    zoomOut->setObjectName(QStringLiteral("vpZoomOut"));
    zoomOut->setText(QStringLiteral("−"));
    zoomOut->setToolTip(tr("Zoom Out"));
    auto* zoomIn = new QToolButton(this);
    zoomIn->setObjectName(QStringLiteral("vpZoomIn"));
    zoomIn->setText(QStringLiteral("+"));
    zoomIn->setToolTip(tr("Zoom In"));
    for (auto* button : {zoomOut, zoomIn}) {
        button->setFixedSize(height, height);
        row->addWidget(button);
        row->addSpacing(Theme::scaled(2));
    }
    connect(zoomOut, &QToolButton::clicked, this, [this] { canvas_->zoomBy(0.5); });
    connect(zoomIn, &QToolButton::clicked, this, [this] { canvas_->zoomBy(2.0); });
    addZoomShortcuts(this, zoomIn, zoomOut);

    zoomLabel_ = new QLineEdit(this);
    zoomLabel_->setObjectName(QStringLiteral("vpZoom"));
    zoomLabel_->setAccessibleName(tr("Zoom percentage"));
    zoomLabel_->setFixedSize(Theme::scaled(68), height);
    zoomLabel_->setAlignment(Qt::AlignCenter);
    zoomLabel_->installEventFilter(this);
    connect(zoomLabel_, &QLineEdit::editingFinished, this, [this] {
        if (!zoomLabel_->isModified()) { return; }
        QString value = zoomLabel_->text().trimmed();
        if (value.endsWith(QLatin1Char('%'))) { value.chop(1); }
        bool ok = false;
        const double percent = value.toDouble(&ok);
        if (ok && std::isfinite(percent) && percent > 0) { canvas_->setZoom(percent / 100.0); }
        updateZoomLabel();
    });
    row->addWidget(zoomLabel_);

    auto* drop = new QToolButton(this);
    drop->setObjectName(QStringLiteral("vpZoomDrop"));
    drop->setToolTip(tr("Zoom presets"));
    drop->setFixedSize(height, height);
    drop->setIcon(icon(QStringLiteral("chevron.down")));
    drop->setIconSize(QSize(Theme::scaled(12), Theme::scaled(12)));
    drop->setPopupMode(QToolButton::InstantPopup);
    auto* menu = new QMenu(drop);
    menu->setObjectName(QStringLiteral("vpZoomMenu"));
    constexpr double levels[] = {0.0625, 0.125, 0.25, 1.0 / 3.0, 0.5, 2.0 / 3.0, 0,
                                 1, 0, 2, 3, 4, 6, 8, 10, 12, 16, 0};
    for (double level : levels) {
        if (level == 0) {
            menu->addSeparator();
        } else {
            menu->addAction(QStringLiteral("%1%").arg(static_cast<int>(level * 100)), this,
                            [this, level] { canvas_->setZoom(level); });
        }
    }
    menu->addAction(tr("Actual Pixels"), this, [this] { canvas_->setZoom(1.0); });
    menu->addAction(tr("Fit in View"), this, [this] { canvas_->fitInView(); });
    menu->addAction(tr("Fit on Screen"), this, [this] { canvas_->fitInView(false); });
    drop->setMenu(menu);
    row->addWidget(drop);
    row->addStretch(1);
    return row;
}

bool VanishingPointDialog::eventFilter(QObject* watched, QEvent* event)
{
    if (watched == zoomLabel_ && event->type() == QEvent::KeyPress) {
        const int key = static_cast<QKeyEvent*>(event)->key();
        if (key == Qt::Key_Return || key == Qt::Key_Enter || key == Qt::Key_Escape) {
            if (key == Qt::Key_Escape) { updateZoomLabel(); }
            canvas_->setFocus();
            return true;
        }
    }
    return QDialog::eventFilter(watched, event);
}

void VanishingPointDialog::updateZoomLabel()
{
    const double percent = canvas_->zoom() * 100.0;
    const int decimals = percent == std::round(percent) ? 0 : (percent < 10.0 ? 2 : 1);
    const QString text = QString::number(percent, 'f', decimals);
    zoomLabel_->setText(text + QLatin1Char('%'));
    setWindowTitle(QStringLiteral("Vanishing Point (%1 @ %2%)").arg(documentName_, text));
}

void VanishingPointDialog::setWorking(bool working)
{
    const auto widgets = findChildren<QWidget*>(QString(), Qt::FindDirectChildrenOnly);
    for (QWidget* widget : widgets) {
        if (widget != cancel_ && widget != help_
            && (widget != canvas_ || floatEdit_ == FloatEdit::None)) {
            widget->setEnabled(!working);
        }
    }
    for (QShortcut* shortcut : findChildren<QShortcut*>()) { shortcut->setEnabled(!working); }
    if (!working) { syncOptions(); }
}

void VanishingPointDialog::pollLifecycle()
{
    if (finished_) { return; }
    if (!view_) { reject(); return; }
    if (opening_) {
        const int result = vp_begin_poll(*view_);
        if (result == 0) {
            QTimer::singleShot(16, this, [this] { pollLifecycle(); });
            return;
        }
        opening_ = false;
        if (result < 0) { reject(); return; }
        ready_ = true;
        if (openingSettings_) { renderGrids_->setChecked(true); }
        canvas_->reload();
        selectTool(vp_plane_count() > 0 ? EditPlane : CreatePlane);
        setWorking(false);
        updateZoomLabel();
    } else if (floatEdit_ != FloatEdit::None) {
        const int result = vp_float_edit_poll(*view_);
        if (result == -2) {
            QTimer::singleShot(16, this, [this] { pollLifecycle(); });
            return;
        }
        if (result < 0) { reject(); return; }
        completeFloatEdit(result);
    } else if (finishing_) {
        const int result = vp_finish_poll(*view_);
        if (result == -2) {
            QTimer::singleShot(16, this, [this] { pollLifecycle(); });
            return;
        }
        finishing_ = false;
        if (result < 0) { reject(); return; }
        if (result > 0) { committed_.append(result); }
        finished_ = true;
        reapVpPreview();
        QDialog::accept();
    }
}

void VanishingPointDialog::finish(bool keep)
{
    if (finished_) { return; }
    if (keep && ready_ && view_) {
        committed_.clear();
        canvas_->flushPendingDelete(false);
        canvas_->cancelPreview();
        if (vp_finish_start(*view_, renderGrids_->isChecked())) {
            ready_ = false;
            finishing_ = true;
            setWorking(true);
            QTimer::singleShot(0, this, [this] { pollLifecycle(); });
            return;
        }
    }
    if (ownsLifecycle_) { vp_lifecycle_cancel(); }
    canvas_->cancelPreview();
    ready_ = false;
    opening_ = false;
    finishing_ = false;
    floatEdit_ = FloatEdit::None;
    finished_ = true;
    reapVpPreview();
}

void VanishingPointDialog::accept()
{
    if (sessionReady() && !finishing_) {
        finish(true);
        if (finished_) { QDialog::reject(); }
    }
}

void VanishingPointDialog::reject()
{
    finish(false);
    QDialog::reject();
}

bool VanishingPointDialog::get(PictureView* view, const QString& documentName,
                               const QList<double>& initial, QList<double>* out, QWidget* parent)
{
    VanishingPointDialog dialog(view, documentName, parent, initial);
    if (!dialog.ready()) {
        return false;
    }
    if (runDialog(dialog, parent) != QDialog::Accepted || dialog.committed().size() != 1) {
        return false;
    }
    *out = dialog.committed();
    return true;
}

} // namespace pictura

#include "moc_vp_dialog.cpp"
