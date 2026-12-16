#include "puppet_warp_editor.h"
#include "api/transform_bridge.h"
#include "image_view.h"
#include "icons.h"
#include "puppet_warp_overlay.h"
#include "tools.h"

#include <QtCore/QPointer>
#include <QtCore/QSignalBlocker>
#include <QtCore/QTimer>
#include <QtGui/QKeyEvent>
#include <QtGui/QKeySequence>
#include <QtWidgets/QCheckBox>
#include <QtWidgets/QComboBox>
#include <QtWidgets/QDoubleSpinBox>
#include <QtWidgets/QHBoxLayout>
#include <QtWidgets/QLabel>
#include <QtWidgets/QLineEdit>
#include <QtWidgets/QAbstractSpinBox>
#include <QtWidgets/QToolButton>
#include <QtWidgets/QSpinBox>
#include <algorithm>
#include <cmath>
#include <limits>
#include <optional>
#include <vector>

namespace pictura {
namespace {
constexpr double kPi = 3.14159265358979323846;
constexpr double kDegrees = 180.0 / kPi;
double length(QPointF p) { return std::hypot(p.x(), p.y()); }
struct Pin { QPointF rest, target; std::optional<double> angle; unsigned ordinal; bool selected = false; };
struct Pins { QList<Pin> items; std::optional<unsigned> active; };
}

struct PuppetWarpEditor::State {
    explicit State(PuppetWarpEditor* owner) : owner(owner) {
        timer.setSingleShot(true);
        timer.setInterval(16);
        QObject::connect(&timer, &QTimer::timeout, owner, [this] { rebuild(); });
    }
    PuppetWarpEditor* owner;
    QPointer<PictureView> view;
    QPointer<ImageView> canvas;
    std::optional<::rust::Box<PuppetWarpSession>> session;
    QPointer<QWidget> options;
    QComboBox *mode = nullptr, *density = nullptr, *rotate = nullptr;
    QSpinBox* expansion = nullptr;
    QDoubleSpinBox* angle = nullptr;
    QCheckBox* mesh = nullptr;
    QToolButton *forward = nullptr, *backward = nullptr, *apply = nullptr;
    QLabel* status = nullptr;
    QTimer timer;
    Pins pins;
    QList<Pins> past;
    std::optional<Pins> beforeDrag;
    QList<Pin> dragStart;
    QPointF start, ringStart, origin, hover;
    std::optional<unsigned> ring;
    Qt::KeyboardModifiers mods = Qt::NoModifier;
    enum class Drag { None, Move, Rotate } drag = Drag::None;
    double ringAngle = 0;
    unsigned nextOrdinal = 0;
    bool dragChanged = false, hidden = false, ready = false, changed = false;
    bool meshDirty = true;
    int meshState = 0;
    int startingExpansion = 2;

    qsizetype activeIndex() const {
        for (qsizetype i = 0; i < pins.items.size(); ++i)
            if (pins.items[i].ordinal == pins.active) return i;
        return -1;
    }
    void remember(Pins p) {
        if (past.size() == 32) past.removeFirst();
        past.append(std::move(p));
    }
    void overlay() {
        if (!canvas || !session) {
            return;
        }
        PuppetWarpOverlay result;
        if (ready && mesh && mesh->isChecked()) {
            const auto triangles = puppet_warp_triangles(**session);
            for (std::size_t i = 0; i + 5 < triangles.size(); i += 6) {
                QPolygonF triangle;
                for (std::size_t j = i; j < i + 6; j += 2)
                    triangle << (origin + QPointF(triangles[j], triangles[j + 1]));
                result.mesh.append(triangle);
            }
        }
        if (!hidden) for (const auto& pin : pins.items) {
            result.pins.append({origin + pin.target, pin.selected, pins.active == pin.ordinal});
            if (ring == pin.ordinal) result.ring = origin + pin.target;
        }
        canvas->setPuppetWarpOverlay(std::move(result));
    }
    void sync() {
        if (!rotate) {
            return;
        }
        const auto i = activeIndex();
        const auto a = i >= 0 ? pins.items[i].angle : std::nullopt;
        const QSignalBlocker b1(rotate), b2(angle);
        rotate->setEnabled(i >= 0); rotate->setCurrentIndex(a ? 1 : 0);
        angle->setEnabled(i >= 0 && a.has_value()); angle->setValue(a.value_or(0) * kDegrees);
        forward->setEnabled(i >= 0 && i + 1 < pins.items.size());
        backward->setEnabled(i > 0);
        overlay();
    }
    void queue(bool meshChanged = true) {
        meshDirty |= meshChanged;
        if (session && !timer.isActive()) {
            timer.start();
        }
        overlay();
    }
    void select(qsizetype i, bool extend) {
        if (!extend) for (auto& p : pins.items) p.selected = false;
        pins.active.reset();
        if (i >= 0) { pins.items[i].selected = true; pins.active = pins.items[i].ordinal; }
        sync();
    }
    qsizetype hit(QPointF doc, bool ringOnly) const {
        if (!canvas) {
            return -1;
        }
        const QPointF at = canvas->imageToWidget(doc);
        for (qsizetype i = pins.items.size(); i-- > 0;) {
            const double d = length(at - canvas->imageToWidget(origin + pins.items[i].target));
            if (ringOnly ? std::abs(d - kPuppetWarpRingRadius) <= 6 : d <= 8) return i;
        }
        return -1;
    }
    void finishDrag() {
        if (dragChanged && beforeDrag) remember(std::move(*beforeDrag));
        beforeDrag.reset(); dragStart.clear(); dragChanged = false; drag = Drag::None;
    }
    void setAngle(std::optional<double> value) {
        const auto i = activeIndex();
        if (i < 0 || pins.items[i].angle == value) {
            return;
        }
        remember(pins); pins.items[i].angle = value; sync(); queue();
    }
    void reorder(int direction) {
        const auto i = activeIndex(), next = i + direction;
        if (i < 0 || next < 0 || next >= pins.items.size()) {
            return;
        }
        remember(pins); pins.items.swapItemsAt(i, next); sync(); queue();
    }
    void reset() {
        finishDrag(); pins = {}; past.clear(); ring.reset(); nextOrdinal = 0; hidden = false;
        { const QSignalBlocker a(mode), b(density), c(expansion), d(mesh);
          mode->setCurrentIndex(1); density->setCurrentIndex(1); expansion->setValue(startingExpansion); mesh->setChecked(true); }
        meshDirty = true;
        sync();
        rebuild(true);
    }
    void rebuild(bool fallback = false) {
        timer.stop();
        if (!session || !view || !canvas || !mode) {
            return;
        }
        if (!puppet_warp_current(*view, **session)) {
            ready = false;
            canvas->clearPuppetWarpPresentation();
            apply->setEnabled(false);
            return;
        }
        if (meshDirty) {
            std::vector<double> packed;
            for (const auto& p : pins.items) {
                packed.insert(packed.end(), {p.rest.x(), p.rest.y(), p.target.x(), p.target.y(),
                    p.angle.value_or(std::numeric_limits<double>::quiet_NaN()), double(p.ordinal)});
            }
            const auto configure = [&] {
                return puppet_warp_configure(**session,
                    ::rust::Slice<const double>(packed.data(), packed.size()),
                    mode->currentIndex(), density->currentIndex(), expansion->value());
            };
            meshState = configure();
            if (fallback && meshState <= 0 && expansion->value() == 2) {
                const QSignalBlocker block(expansion);
                expansion->setValue(0);
                startingExpansion = 0;
                meshState = configure();
            }
            meshDirty = false;
        }
        changed = meshState == 2;
        ready = meshState > 0;
        bool workRefused = false;
        if (ready && changed) {
            QPolygonF visible;
            visible << canvas->widgetToImage({0, 0})
                    << canvas->widgetToImage({double(canvas->width()), 0})
                    << canvas->widgetToImage({double(canvas->width()), double(canvas->height())})
                    << canvas->widgetToImage({0, double(canvas->height())});
            const QRect viewport = visible.boundingRect().toAlignedRect()
                .intersected(QRect(QPoint(0, 0), canvas->documentSize()));
            const auto damage = puppet_warp_workspace_damage(*view, **session);
            QList<QRect> areas;
            if (damage.empty()) {
                ready = false;
            } else if (damage[0] == 0) {
                if (!viewport.isEmpty()) areas.append(viewport);
            } else if (damage.size() == 9 && damage[0] == 1) {
                for (int i : {1, 5}) {
                    const QRect rect(damage[i], damage[i + 1], damage[i + 2] - damage[i],
                                     damage[i + 3] - damage[i + 1]);
                    const QRect clipped = rect.intersected(viewport);
                    if (!clipped.isEmpty()) areas.append(clipped);
                }
            } else {
                ready = false;
            }
            int level = ImageView::presentLevelForZoom(canvas->zoom(), 16);
            auto alignedAtLevel = [](QRect area, int level) {
                const int step = 1 << level;
                const int left = (area.x() / step) * step;
                const int top = (area.y() / step) * step;
                const int right = ((area.x() + area.width() + step - 1) / step) * step;
                const int bottom = ((area.y() + area.height() + step - 1) / step) * step;
                return QRect(left, top, right - left, bottom - top);
            };
            QList<QRect> aligned;
            for (;;) {
                aligned.clear();
                for (const QRect& area : areas) aligned.append(alignedAtLevel(area, level));
                if (aligned.size() == 2 && aligned[0].intersects(aligned[1])) {
                    aligned[0] = aligned[0].united(aligned[1]);
                    aligned.removeLast();
                }
                quint64 outputPixels = 0;
                const int step = 1 << level;
                for (const QRect& area : aligned)
                    outputPixels += quint64(area.width() / step) * quint64(area.height() / step);
                if (outputPixels <= 1024u * 1024u || level == 20) break;
                ++level;
            }
            quint64 work = 0;
            for (const QRect& area : aligned)
                work += quint64(area.width()) * quint64(area.height());
            if (work > 8u * 1024u * 1024u) {
                ready = false;
                workRefused = true;
            }
            QList<QPair<QRect, QImage>> patches;
            if (ready) {
                for (const QRect& area : aligned) {
                    QImage image = puppet_warp_workspace_preview(*view, **session, area, unsigned(level));
                    if (image.isNull()) { ready = false; break; }
                    patches.append(qMakePair(area, std::move(image)));
                }
            }
            if (ready) {
                constexpr int maxMaskOverlaySide = 1024;
                canvas->setPuppetWarpPreview(std::move(patches),
                    puppet_warp_workspace_mask_overlay(*view, **session, maxMaskOverlaySide));
            }
        } else if (ready) {
            canvas->setPuppetWarpPreview({});
        }
        if (!ready) {
            canvas->clearPuppetWarpPresentation();
        }
        apply->setEnabled(ready);
        status->setText(ready ? QString() : workRefused
            ? owner->tr("Preview is too large. Zoom in to continue.")
            : owner->tr("This mesh exceeds the preview or output limits."));
        overlay();
    }
};

PuppetWarpEditor::PuppetWarpEditor(QObject* parent) : QObject(parent), state_(std::make_unique<State>(this)) {}
PuppetWarpEditor::~PuppetWarpEditor() { end(); }
QWidget* PuppetWarpEditor::buildOptions(QWidget* parent) {
    auto& s = *state_;
    if (s.options) {
        return s.options;
    }
    auto* page = new QWidget(parent); s.options = page;
    page->setObjectName(QStringLiteral("puppetWarpOptions"));
    auto* layout = new QHBoxLayout(page); layout->setContentsMargins(4, 2, 4, 2);
    auto combo = [&](const char* name, const QString& label, const QStringList& choices) {
        layout->addWidget(new QLabel(label, page)); auto* box = new QComboBox(page);
        box->setObjectName(QString::fromLatin1(name)); box->addItems(choices); layout->addWidget(box); return box;
    };
    s.mode = combo("puppetWarpMode", tr("Mode:"), {tr("Rigid"), tr("Normal"), tr("Distort")});
    s.density = combo("puppetWarpDensity", tr("Density:"), {tr("Fewer Points"), tr("Normal"), tr("More Points")});
    layout->addWidget(new QLabel(tr("Expansion:"), page));
    s.expansion = new QSpinBox(page); s.expansion->setObjectName(QStringLiteral("puppetWarpExpansion"));
    s.expansion->setRange(0, 256); s.expansion->setKeyboardTracking(false); s.expansion->setSuffix(tr(" px")); layout->addWidget(s.expansion);
    s.mesh = new QCheckBox(tr("Show Mesh"), page); s.mesh->setObjectName(QStringLiteral("puppetWarpShowMesh")); layout->addWidget(s.mesh);
    layout->addWidget(new QLabel(tr("Pin Depth:"), page));
    auto iconButton = [&](const char* name, const char* iconName, const QString& tip) {
        auto* button = new QToolButton(page);
        button->setObjectName(QString::fromLatin1(name));
        button->setIcon(icon(QString::fromLatin1(iconName)));
        button->setIconSize(QSize(18, 18));
        button->setAutoRaise(true);
        button->setFocusPolicy(Qt::NoFocus);
        button->setToolTip(tip);
        layout->addWidget(button);
        return button;
    };
    s.forward = iconButton("puppetWarpForward", "chevron.up", tr("Move pin forward"));
    s.backward = iconButton("puppetWarpBackward", "chevron.down", tr("Move pin backward"));
    s.rotate = combo("puppetWarpRotateMode", tr("Rotate:"), {tr("Auto"), tr("Fixed")});
    s.angle = new QDoubleSpinBox(page);
    s.angle->setObjectName(QStringLiteral("puppetWarpAngle"));
    s.angle->setRange(-180, 180);
    s.angle->setDecimals(1);
    s.angle->setSuffix(QStringLiteral("°"));
    s.angle->setKeyboardTracking(false);
    layout->addWidget(s.angle);
    auto* reset = iconButton("puppetWarpReset", "layers.reset", tr("Reset Puppet Warp"));
    auto* cancel = iconButton("puppetWarpCancel", "crop.cancel", tr("Cancel (Esc)"));
    s.apply = iconButton("puppetWarpApply", "crop.apply", tr("Apply (Enter)"));
    s.status = new QLabel(page); s.status->setObjectName(QStringLiteral("puppetWarpStatus")); layout->addWidget(s.status); layout->addStretch();
    connect(s.mode, &QComboBox::currentIndexChanged, this, [&s] { s.queue(); });
    connect(s.density, &QComboBox::currentIndexChanged, this, [&s] { s.queue(); });
    connect(s.expansion, &QSpinBox::valueChanged, this, [&s] { s.queue(); });
    connect(s.mesh, &QCheckBox::toggled, this, [&s] { s.overlay(); });
    connect(s.rotate, &QComboBox::currentIndexChanged, this, [&s](int index) { s.setAngle(index == 0 ? std::nullopt : std::optional<double>(s.angle->value() / kDegrees)); });
    connect(s.angle, &QDoubleSpinBox::valueChanged, this, [&s](double value) { s.setAngle(value / kDegrees); });
    connect(s.forward, &QToolButton::clicked, this, [&s] { s.reorder(1); });
    connect(s.backward, &QToolButton::clicked, this, [&s] { s.reorder(-1); });
    connect(reset, &QToolButton::clicked, this, [&s] { s.reset(); });
    connect(cancel, &QToolButton::clicked, this, [this] { if (auto* c = qobject_cast<ToolController*>(this->parent())) c->cancelPuppetWarp(); });
    connect(s.apply, &QToolButton::clicked, this, [this] { if (auto* c = qobject_cast<ToolController*>(this->parent())) c->commitPuppetWarp(); });
    page->installEventFilter(this);
    for (auto* child : page->findChildren<QWidget*>()) child->installEventFilter(this);
    s.reset(); return page;
}

bool PuppetWarpEditor::begin(PictureView* view, ImageView* canvas) {
    end();
    if (!view || !canvas || !state_->options) {
        return false;
    }
    auto& s = *state_; s.view = view; s.canvas = canvas; s.session.emplace(puppet_warp_begin(*view));
    s.startingExpansion = 2; s.meshDirty = true;
    const auto frame = puppet_warp_frame(**s.session);
    if (frame.size() != 4) {
        end();
        return false;
    }
    s.origin = QPointF(frame[0], frame[1]);
    canvas->installEventFilter(this);
    connect(canvas, &ImageView::viewChanged, this, [this] { state_->queue(false); });
    connect(canvas, &ImageView::zoomChanged, this, [this](double) { state_->queue(false); });
    s.reset();
    if (!s.ready) { end(); return false; }
    return true;
}
void PuppetWarpEditor::end() {
    auto& s = *state_; s.timer.stop();
    if (s.canvas) { s.canvas->removeEventFilter(this); s.canvas->clearPuppetWarpPresentation(); disconnect(s.canvas, nullptr, this, nullptr); }
    s.session.reset(); s.view.clear(); s.canvas.clear(); s.pins = {}; s.past.clear(); s.beforeDrag.reset(); s.drag = State::Drag::None; s.ready = false;
}
bool PuppetWarpEditor::active() const { return state_->session.has_value(); }
bool PuppetWarpEditor::current() const { const auto& s = *state_; return s.session && s.view && s.canvas && puppet_warp_current(*s.view, **s.session); }
bool PuppetWarpEditor::seed(const QString& params) {
    auto& s = *state_;
    if (!current()) {
        return false;
    }
    const auto packed = puppet_warp_seed(**s.session, params);
    if (packed.size() < 3 || (packed.size() - 3) % 6 != 0) {
        return false;
    }
    s.reset();
    {
        const QSignalBlocker a(s.mode), b(s.density), c(s.expansion);
        s.mode->setCurrentIndex(int(packed[0]));
        s.density->setCurrentIndex(int(packed[1]));
        s.expansion->setValue(int(packed[2]));
    }
    for (std::size_t i = 3; i + 5 < packed.size(); i += 6) {
        const double angle = packed[i + 4];
        const auto ordinal = unsigned(packed[i + 5]);
        s.pins.items.append(Pin{{packed[i], packed[i + 1]}, {packed[i + 2], packed[i + 3]},
            std::isnan(angle) ? std::nullopt : std::optional<double>(angle), ordinal});
        s.nextOrdinal = std::max(s.nextOrdinal, ordinal + 1);
    }
    s.meshDirty = true;
    s.sync();
    s.rebuild();
    return s.ready;
}
bool PuppetWarpEditor::changed() const { return state_->ready && state_->changed; }
QString PuppetWarpEditor::recorded() const { const auto& s = *state_; return s.session ? QString(puppet_warp_record(**s.session)) : QString(); }
bool PuppetWarpEditor::commit() { auto& s = *state_; s.finishDrag(); s.rebuild(); return s.ready && current() && puppet_warp_commit(*s.view, **s.session); }
void PuppetWarpEditor::press(QPointF doc, Qt::KeyboardModifiers modifiers) {
    auto& s = *state_; if (!current() || s.hidden) return;
    s.mods = modifiers; s.finishDrag(); auto hit = s.hit(doc, false);
    if (modifiers.testFlag(Qt::AltModifier)) {
        if (hit >= 0) { s.remember(s.pins); s.pins.items.removeAt(hit); s.select(-1, false); s.ring.reset(); s.queue(); return; }
        hit = s.hit(doc, true); if (hit < 0) return;
        s.select(hit, false); s.drag = State::Drag::Rotate; s.beforeDrag = s.pins; s.rebuild();
        s.ringAngle = puppet_warp_pin_angle(**s.session, s.pins.items[hit].ordinal);
        s.ringStart = s.canvas->imageToWidget(doc) - s.canvas->imageToWidget(s.origin + s.pins.items[hit].target);
        s.ring = s.pins.active; s.overlay(); return;
    }
    const bool extend = modifiers.testFlag(Qt::ShiftModifier); s.beforeDrag = s.pins;
    if (hit < 0) {
        if (s.pins.items.size() >= 32) { s.status->setText(tr("The mesh supports up to 32 pins.")); s.beforeDrag.reset(); return; }
        s.rebuild(); const QPointF point = doc - s.origin; const auto source = puppet_warp_hit(**s.session, point.x(), point.y());
        if (source.size() != 2) { s.select(-1, extend); s.beforeDrag.reset(); return; }
        const QPointF rest(source[0], source[1]);
        if (std::any_of(s.pins.items.cbegin(), s.pins.items.cend(), [rest](const Pin& p) { return length(p.rest - rest) < 0.01; })) { s.beforeDrag.reset(); return; }
        s.pins.items.append(Pin{rest, point, {}, s.nextOrdinal++}); hit = s.pins.items.size() - 1; s.dragChanged = true;
    }
    s.select(hit, extend); s.start = doc; s.dragStart = s.pins.items; s.drag = State::Drag::Move; s.queue();
}
void PuppetWarpEditor::move(QPointF doc) {
    auto& s = *state_; if (!current()) return; s.hover = doc;
    if (s.drag == State::Drag::None) { const auto i = s.mods.testFlag(Qt::AltModifier) && !s.hidden ? s.hit(doc, true) : -1; s.ring = i >= 0 ? std::optional<unsigned>(s.pins.items[i].ordinal) : std::nullopt; s.overlay(); return; }
    if (s.drag == State::Drag::Rotate) {
        const auto i = s.activeIndex(); if (i < 0) return;
        const auto direction = s.canvas->imageToWidget(doc) - s.canvas->imageToWidget(s.origin + s.pins.items[i].target);
        const double delta = std::atan2(direction.y(), direction.x()) - std::atan2(s.ringStart.y(), s.ringStart.x());
        if (std::abs(delta) > 1e-6 || s.dragChanged) { s.pins.items[i].angle = std::remainder(s.ringAngle + delta, 2 * kPi); s.dragChanged = true; s.sync(); }
    } else {
        const auto delta = doc - s.start;
        if (length(delta) > 1e-6 || s.dragChanged) { for (qsizetype i = 0; i < s.pins.items.size(); ++i) if (s.pins.items[i].selected) s.pins.items[i].target = s.dragStart[i].target + delta; s.dragChanged = true; }
    }
    s.queue();
}
void PuppetWarpEditor::release(QPointF doc) { if (state_->drag != State::Drag::None) { move(doc); state_->finishDrag(); } }
void PuppetWarpEditor::modifiers(Qt::KeyboardModifiers modifiers) { state_->mods = modifiers; if (!modifiers.testFlag(Qt::AltModifier) && state_->drag != State::Drag::Rotate) { state_->ring.reset(); state_->overlay(); } }
void PuppetWarpEditor::focusLost() { auto& s = *state_; s.hidden = false; s.ring.reset(); s.finishDrag(); s.overlay(); }
bool PuppetWarpEditor::eventFilter(QObject* watched, QEvent* event) {
    auto& s = *state_; if (!active()) return QObject::eventFilter(watched, event);
    if (event->type() == QEvent::FocusOut && watched == s.canvas) { focusLost(); return false; }
    if (event->type() == QEvent::Resize && watched == s.canvas) { s.queue(false); return false; }
    const bool textInput = qobject_cast<QLineEdit*>(watched)
        || qobject_cast<QAbstractSpinBox*>(watched);
    if (event->type() == QEvent::ShortcutOverride && !textInput) {
        const auto& key = *static_cast<QKeyEvent*>(event);
        const bool owned = (key.key() == Qt::Key_H && key.modifiers() == Qt::NoModifier)
            || key.key() == Qt::Key_Return
            || key.key() == Qt::Key_Enter || key.key() == Qt::Key_Escape
            || key.key() == Qt::Key_Delete || key.key() == Qt::Key_Backspace
            || key.matches(QKeySequence::Undo) || key.matches(QKeySequence::SelectAll)
            || (key.key() == Qt::Key_D && key.modifiers().testFlag(Qt::ControlModifier));
        if (owned) {
            event->accept();
            return true;
        }
    }
    if (event->type() == QEvent::KeyRelease) {
        auto* key = static_cast<QKeyEvent*>(event);
        if (key->key() == Qt::Key_H && s.hidden && !key->isAutoRepeat()) { s.hidden = false; s.overlay(); return true; }
        if (key->key() == Qt::Key_Alt) modifiers(key->modifiers());
    }
    if (event->type() != QEvent::KeyPress || textInput) return QObject::eventFilter(watched, event);
    auto& key = *static_cast<QKeyEvent*>(event);
    modifiers(key.modifiers());
    if (key.key() == Qt::Key_H && key.modifiers() == Qt::NoModifier) {
        s.hidden = true;
        s.overlay();
        return true;
    }
    if (key.key() == Qt::Key_Return || key.key() == Qt::Key_Enter) { if (auto* c = qobject_cast<ToolController*>(this->parent())) c->commitPuppetWarp(); return true; }
    if (key.key() == Qt::Key_Escape) { if (auto* c = qobject_cast<ToolController*>(this->parent())) c->cancelPuppetWarp(); return true; }
    if (s.drag != State::Drag::None) return false;
    if (key.key() == Qt::Key_Delete || key.key() == Qt::Key_Backspace) { if (s.activeIndex() >= 0) { s.remember(s.pins); s.pins.items.removeIf([](const Pin& p) { return p.selected; }); s.select(-1, false); s.ring.reset(); s.queue(); } return true; }
    if (key.matches(QKeySequence::Undo)) { if (!s.past.isEmpty()) { s.pins = s.past.takeLast(); s.ring.reset(); s.sync(); s.queue(); } return true; }
    if (key.matches(QKeySequence::SelectAll)) { for (auto& p : s.pins.items) p.selected = true; if (!s.pins.active && !s.pins.items.isEmpty()) s.pins.active = s.pins.items.constLast().ordinal; s.sync(); return true; }
    if (key.key() == Qt::Key_D && key.modifiers().testFlag(Qt::ControlModifier)) { s.select(-1, false); return true; }
    return QObject::eventFilter(watched, event);
}
}
