#include "layer_style_dialog.h"

#include "blend_modes.h"
#include "layer_style_contour.h"
#include "api/layers_api.h"
#include "color_picker_dialog.h"
#include "image_view.h"
#include "panels/angle_dial.h"
#include "panels/color_swatch_widget.h"
#include "panels/jump_slider.h"
#include "preset_store.h"

#include <QtCore/QSignalBlocker>
#include <QtCore/QVariant>
#include <QtGui/QAction>
#include <QtGui/QMouseEvent>
#include <QtGui/QStandardItemModel>
#include <QtWidgets/QApplication>
#include <QtWidgets/QCheckBox>
#include <QtWidgets/QInputDialog>
#include <QtWidgets/QLabel>
#include <QtWidgets/QLineEdit>
#include <QtWidgets/QMenu>
#include <QtWidgets/QMessageBox>
#include <QtWidgets/QToolButton>
#include <QtWidgets/QComboBox>
#include <QtWidgets/QHBoxLayout>
#include <QtWidgets/QListWidget>
#include <QtWidgets/QPushButton>
#include <QtWidgets/QSlider>
#include <QtWidgets/QSpinBox>
#include <QtWidgets/QStackedWidget>
#include <QtWidgets/QVBoxLayout>

#include <QtCore/QtMath>

#include <cmath>
#include <cstdint>

#include "api/layers_bridge.h"

namespace pictura {

namespace {

QString effectKind(const QString& key)
{
    return key.section(QLatin1Char('#'), 0, 0);
}

int effectIndex(const QString& key)
{
    return key.section(QLatin1Char('#'), 1, 1).toInt();
}

QString instanceKey(const QString& kind, int index)
{
    return index == 0 ? kind : kind + QLatin1Char('#') + QString::number(index);
}

QString enabledKey(const QString& row)
{
    if (row == QLatin1String("@contour")) return QStringLiteral("bevel.edgeContourOn");
    if (row == QLatin1String("@texture")) return QStringLiteral("bevel.textureOn");
    return row.isEmpty() || row.startsWith(QLatin1Char('@')) ? QString()
                                                           : row + QStringLiteral(".on");
}

QColor unpack(double packed)
{
    const int v = std::isfinite(packed) ? qBound(0, int(packed + 0.5), 0xffffff) : 0;
    return QColor((v >> 16) & 0xff, (v >> 8) & 0xff, v & 0xff);
}

double pack(const QColor& c)
{
    return double((c.red() << 16) | (c.green() << 8) | c.blue());
}

// CS6's Distance scale: v = a·(e^(k·t) − 1) over t in [0, 1], fitted so t = ½
// is 61 px and t = 1 is 30000 px. With r = e^(k/2), r + 1 = 30000 / 61.
constexpr int kDistanceSteps = 1000;
const double kDistanceR = 30000.0 / 61.0 - 1.0;
const double kDistanceK = 2.0 * std::log(kDistanceR);
const double kDistanceA = 61.0 / (kDistanceR - 1.0);

ImageView* canvasUnder(QObject* object)
{
    for (auto* w = qobject_cast<QWidget*>(object); w; w = w->parentWidget()) {
        if (auto* view = qobject_cast<ImageView*>(w)) {
            return view;
        }
    }
    return nullptr;
}

void paintSwatch(ColorSwatchWidget* button, const QColor& color)
{
    button->setColor(color);
}

} // namespace

QStringList LayerStyleDialog::effectKeys()
{
    // Must match the engine's effect table (`layer_style_effect_names`);
    // `tst_layers_effects::effectOrderingMatchesTheDialog` guards the pair.
    return {QStringLiteral("bevel"),        QStringLiteral("stroke"),
            QStringLiteral("innerShadow"),  QStringLiteral("innerGlow"),
            QStringLiteral("satin"),        QStringLiteral("colorOverlay"),
            QStringLiteral("gradientOverlay"), QStringLiteral("patternOverlay"),
            QStringLiteral("outerGlow"),    QStringLiteral("dropShadow")};
}

QString LayerStyleDialog::effectTitle(const QString& key)
{
    if (key == QLatin1String("bevel")) {
        return tr("Bevel & Emboss");
    }
    if (key == QLatin1String("stroke")) {
        return tr("Stroke");
    }
    if (key == QLatin1String("innerShadow")) {
        return tr("Inner Shadow");
    }
    if (key == QLatin1String("innerGlow")) {
        return tr("Inner Glow");
    }
    if (key == QLatin1String("satin")) {
        return tr("Satin");
    }
    if (key == QLatin1String("colorOverlay")) {
        return tr("Color Overlay");
    }
    if (key == QLatin1String("gradientOverlay")) {
        return tr("Gradient Overlay");
    }
    if (key == QLatin1String("patternOverlay")) {
        return tr("Pattern Overlay");
    }
    if (key == QLatin1String("outerGlow")) {
        return tr("Outer Glow");
    }
    if (key == QLatin1String("dropShadow")) {
        return tr("Drop Shadow");
    }
    return key;
}

QString LayerStyleDialog::effectInstanceTitle(const QString& key, bool numbered)
{
    const QString title = effectTitle(effectKind(key));
    const int index = effectIndex(key);
    return numbered || index > 0 ? tr("%1 %2").arg(title).arg(index + 1) : title;
}

LayerStyleDialog::LayerStyleDialog(PictureView* view, const QString& path, const QString& effect,
                                   QWidget* parent)
    : QDialog(parent), view_(view), path_(path)
{
    setObjectName(QStringLiteral("layerStyleDialog"));
    previewSession_ = view_ && layer_style_begin_preview(*view_);
    blendingOnly_ = view_ && pictura::layers_api::rowForPath(*view_, path_).kind
                                    == QLatin1String("group");
    setWindowTitle(tr("Layer Style"));
    resize(720, 520);

    auto* shell = new QVBoxLayout(this);
    auto* outer = new QHBoxLayout;
    shell->addLayout(outer, 1);
    list_ = new QListWidget;
    list_->setObjectName(QStringLiteral("layerStyleList"));
    list_->setFixedWidth(190);
    outer->addWidget(list_);

    pages_ = new QStackedWidget;
    outer->addWidget(pages_, 1);

    auto* buttons = new QVBoxLayout;
    auto* ok = new QPushButton(tr("OK"));
    ok->setObjectName(QStringLiteral("layerStyleOk"));
    ok->setDefault(true);
    auto* cancel = new QPushButton(tr("Cancel"));
    cancel->setObjectName(QStringLiteral("layerStyleCancel"));
    buttons->addWidget(ok);
    buttons->addWidget(cancel);
    auto* preview = new QCheckBox(tr("Preview"), this);
    preview->setObjectName(QStringLiteral("layerStylePreview"));
    preview->setChecked(true);
    preview->setEnabled(previewSession_);
    connect(preview, &QCheckBox::toggled, this, [this](bool on) {
        if (view_ && previewSession_) layer_style_show_preview(*view_, on);
    });
    buttons->addWidget(preview);
    if (!blendingOnly_) {
        auto* newStyle = new QPushButton(tr("New Style…"), this);
        newStyle->setObjectName(QStringLiteral("layerStyleNewPreset"));
        connect(newStyle, &QPushButton::clicked, this, &LayerStyleDialog::saveStyle);
        buttons->addWidget(newStyle);
    }
    buttons->addStretch();
    outer->addLayout(buttons);

    if (!blendingOnly_) {
        auto* footer = new QHBoxLayout;
        shell->addLayout(footer);
        auto* visible = new QToolButton(this);
        visible->setObjectName(QStringLiteral("layerStyleEffects"));
        visible->setText(tr("Effects"));
        visible->setPopupMode(QToolButton::InstantPopup);
        auto* menu = new QMenu(visible);
        visible->setMenu(menu);
        connect(menu, &QMenu::aboutToShow, this, [this, menu] { populateVisibility(menu); });
        footer->addWidget(visible);
        footer->addStretch();
        const auto action = [this, footer](const QString& label, const char* name, const char* command) {
            auto* button = new QPushButton(label, this);
            button->setAutoDefault(false);
            button->setObjectName(QLatin1String(name));
            footer->addWidget(button);
            connect(button, &QPushButton::clicked, this, [this, command] {
                editInstances(QLatin1String(command));
            });
            return button;
        };
        add_ = action(tr("+ Add effect"), "layerStyleAddEffect", "add");
        earlier_ = action(tr("Move up"), "layerStyleMoveUp", "up");
        later_ = action(tr("Move down"), "layerStyleMoveDown", "down");
        remove_ = action(tr("Remove"), "layerStyleRemoveEffect", "delete");
    }

    rebuildPages();
    connect(list_, &QListWidget::currentRowChanged, pages_, &QStackedWidget::setCurrentIndex);
    connect(list_, &QListWidget::itemChanged, this, &LayerStyleDialog::onListChanged);
    connect(list_, &QListWidget::currentRowChanged, this, [this] { refreshFooter(); });
    connect(ok, &QPushButton::clicked, this, &QDialog::accept);
    connect(cancel, &QPushButton::clicked, this, &QDialog::reject);

    const int row = blendingOnly_ ? 0 : qMax(0, keys_.indexOf(effect));
    list_->setCurrentRow(row);
    if (!effect.isEmpty() && !blendingOnly_
        && value(effect + QStringLiteral(".on")) < 0.5
        && (list_->item(row)->flags() & Qt::ItemIsUserCheckable)) {
        list_->item(row)->setCheckState(Qt::Checked);
    }
    refreshFooter();
}

LayerStyleDialog::~LayerStyleDialog()
{
    if (previewSession_ && view_) {
        layer_style_end_preview(*view_, false, dirty_, QString());
    }
}

void LayerStyleDialog::rebuildPages()
{
    const QString selected = keys_.value(list_->currentRow());
    const QSignalBlocker block(list_);
    list_->clear();
    keys_.clear();
    while (pages_->count()) delete pages_->widget(0);
    addFixedPage(tr("Blending Options"), buildBlendingOptionsPage());
    if (!blendingOnly_) {
        addFixedPage(tr("Styles"), buildStylesPage(), QStringLiteral("@styles"));
    }
    addEffect(QStringLiteral("bevel"), tr("Bevel & Emboss"), buildBevelPage());
    if (!blendingOnly_) {
        addEffect(QStringLiteral("@contour"), tr("    Contour"), buildContourPage());
        addEffect(QStringLiteral("@texture"), tr("    Texture"), buildTexturePage());
    }
    const auto repeat = [this](const QString& kind, auto build) {
        const int count = view_ ? layer_style_instance_count(*view_, path_, kind) : 0;
        for (int index = 0; index < qMax(1, count); ++index) {
            const QString key = instanceKey(kind, index);
            addEffect(key, effectInstanceTitle(key, count > 1), build(key));
        }
    };
    repeat(QStringLiteral("stroke"), [this](const QString& key) { return buildStrokePage(key); });
    repeat(QStringLiteral("innerShadow"), [this](const QString& key) { return buildShadowPage(key, true); });
    addEffect(QStringLiteral("innerGlow"), tr("Inner Glow"), buildGlowPage(QStringLiteral("innerGlow"), true));
    addEffect(QStringLiteral("satin"), tr("Satin"), buildSatinPage());
    repeat(QStringLiteral("colorOverlay"), [this](const QString& key) { return buildColorOverlayPage(key); });
    repeat(QStringLiteral("gradientOverlay"), [this](const QString& key) { return buildGradientOverlayPage(key); });
    addEffect(QStringLiteral("patternOverlay"), tr("Pattern Overlay"), buildPatternOverlayPage());
    addEffect(QStringLiteral("outerGlow"), tr("Outer Glow"), buildGlowPage(QStringLiteral("outerGlow"), false));
    repeat(QStringLiteral("dropShadow"), [this](const QString& key) { return buildShadowPage(key, false); });

    const int row = qMax(0, keys_.indexOf(selected));
    list_->setCurrentRow(row);
    pages_->setCurrentIndex(row);
    refreshFooter();
}

QWidget* LayerStyleDialog::buildStylesPage()
{
    auto* page = new QWidget;
    auto* layout = new QVBoxLayout(page);
    auto* label = new QLabel(tr("Apply a preset from the Styles library"), page);
    label->setWordWrap(true);
    auto* presets = new QComboBox(page);
    presets->setObjectName(QStringLiteral("layerStylePreset"));
    presets->setPlaceholderText(tr("Choose a style"));
    layout->addWidget(label);
    layout->addWidget(presets);
    layout->addStretch();
    auto& store = PresetStore::current();
    const auto refresh = [presets, &store] {
        const QSignalBlocker block(presets);
        presets->clear();
        for (const auto& entry : store.rows(PresetType::Styles)) {
            presets->addItem(entry.name, entry.native);
        }
        presets->setCurrentIndex(-1);
        presets->setEnabled(presets->count() > 0);
    };
    refresh();
    connect(&store, &PresetStore::changed, presets, [refresh](int type) {
        if (type == int(PresetType::Styles)) refresh();
    });
    connect(presets, &QComboBox::activated, this, [this, presets](int index) {
        const auto data = presets->itemData(index).toByteArray();
        presets->setCurrentIndex(-1);
        if (view_ && layer_style_apply_preset(*view_, path_,
                {reinterpret_cast<const std::uint8_t*>(data.constData()), size_t(data.size())})) {
            dirty_ = true;
            QMetaObject::invokeMethod(this, [this] { rebuildPages(); }, Qt::QueuedConnection);
        }
    });
    return page;
}

void LayerStyleDialog::saveStyle()
{
    bool ok = false;
    const QString name = QInputDialog::getText(this, tr("New Style"), tr("Name"), QLineEdit::Normal,
                                               QString(), &ok).trimmed();
    if (!ok || name.isEmpty() || !view_) return;
    const auto bytes = layer_style_make_preset(*view_, path_, name);
    if (bytes.empty()) {
        QMessageBox::warning(this, tr("New Style"), tr("This layer has no supported effects to save."));
        return;
    }
    PresetRow row;
    row.name = name;
    row.native = QByteArray(reinterpret_cast<const char*>(bytes.data()), qsizetype(bytes.size()));
    QString error;
    if (!PresetStore::current().append(PresetType::Styles, {row}, &error)) {
        QMessageBox::warning(this, tr("New Style"), error);
    }
}

void LayerStyleDialog::refreshFooter()
{
    if (!add_) return;
    const QString key = keys_.value(list_->currentRow());
    const QString kind = effectKind(key);
    const int index = effectIndex(key);
    const bool repeat = kind == QLatin1String("stroke") || kind == QLatin1String("innerShadow")
        || kind == QLatin1String("colorOverlay") || kind == QLatin1String("gradientOverlay")
        || kind == QLatin1String("dropShadow");
    const int count = repeat && view_ ? layer_style_instance_count(*view_, path_, kind) : -1;
    add_->setEnabled(count >= 0 && count < 10);
    add_->setToolTip(repeat && count < 0 ? tr("This layer has unsupported effect data") : QString());
    earlier_->setEnabled(index > 0 && index < count);
    later_->setEnabled(index + 1 < count);
    remove_->setEnabled(index < count);
}

void LayerStyleDialog::editInstances(const QString& action)
{
    const QString key = keys_.value(list_->currentRow());
    const QString kind = effectKind(key);
    const int index = effectIndex(key);
    if (!view_ || !layer_style_edit_instances(*view_, path_, kind, index, action)) return;
    dirty_ = true;
    const int count = layer_style_instance_count(*view_, path_, kind);
    int next = index;
    if (action == QLatin1String("add")) next = count - 1;
    if (action == QLatin1String("up")) --next;
    if (action == QLatin1String("down")) ++next;
    next = qBound(0, next, qMax(0, count - 1));
    rebuildPages();
    list_->setCurrentRow(keys_.indexOf(instanceKey(kind, next)));
}

void LayerStyleDialog::populateVisibility(QMenu* menu)
{
    menu->clear();
    auto* master = menu->addAction(tr("Show Effects"));
    master->setCheckable(true);
    master->setChecked(value(QStringLiteral("fx.visible")) >= 0.5);
    master->setEnabled(view_ && layer_style_has(*view_, path_));
    connect(master, &QAction::triggered, this, [this](bool visible) {
        setValue(QStringLiteral("fx.visible"), visible ? 1.0 : 0.0);
    });
    menu->addSeparator();
    for (int row = 0; row < keys_.size(); ++row) {
        if (enabledKey(keys_.at(row)).isEmpty()) continue;
        auto* action = menu->addAction(list_->item(row)->text().trimmed());
        action->setCheckable(true);
        action->setChecked(list_->item(row)->checkState() == Qt::Checked);
        connect(action, &QAction::triggered, this, [this, row](bool visible) {
            list_->item(row)->setCheckState(visible ? Qt::Checked : Qt::Unchecked);
        });
    }
}

int LayerStyleDialog::currentPage() const
{
    return pages_->currentIndex();
}

int LayerStyleDialog::distanceToSlider(double px)
{
    const double t = std::log(qMax(0.0, px) / kDistanceA + 1.0) / kDistanceK;
    return qBound(0, int(std::lround(t * kDistanceSteps)), kDistanceSteps);
}

double LayerStyleDialog::sliderToDistance(int position)
{
    const double t = double(position) / kDistanceSteps;
    return qBound(0.0, kDistanceA * (std::exp(kDistanceK * t) - 1.0), 30000.0);
}

QString LayerStyleDialog::shadowKey() const
{
    const QString key = keys_.value(currentPage());
    const QString kind = effectKind(key);
    return kind == QLatin1String("dropShadow") || kind == QLatin1String("innerShadow")
        ? key : QString();
}

bool LayerStyleDialog::setShadowOffset(const QPointF& offset)
{
    const QString key = shadowKey();
    // A globally-lit shadow's angle is not local; the drag would overwrite the
    // stored local value the page is keeping for when the flag is turned off.
    if (key.isEmpty() || value(key + QStringLiteral(".useGlobalLight")) >= 0.5) {
        return false;
    }
    // The renderer offsets by (−d·cos θ, d·sin θ): the light comes from θ.
    const double distance = std::hypot(offset.x(), offset.y());
    const QString angleKey = key + QStringLiteral(".angle");
    const QString distanceKey = key + QStringLiteral(".distance");
    if (distance >= 0.5) {
        setValue(angleKey, double(std::lround(qRadiansToDegrees(
                               std::atan2(offset.y(), -offset.x())))));
    }
    setValue(distanceKey, double(std::lround(distance)));
    refreshControls(angleKey);
    refreshControls(distanceKey);
    return true;
}

void LayerStyleDialog::refreshControls(const QString& key)
{
    const double v = value(key);
    if (!std::isfinite(v)) {
        return;
    }
    // A globally-lit control is disabled and shows the document light; a
    // canvas drag must not overwrite that display with the stored local value.
    if (auto* spin = findChild<QSpinBox*>(key); spin && spin->isEnabled()) {
        const QSignalBlocker block(spin);
        spin->setValue(int(std::lround(v)));
    }
    if (auto* slider = findChild<QSlider*>(key + QStringLiteral(".slider"));
        slider && slider->isEnabled()) {
        const QSignalBlocker block(slider);
        slider->setValue(slider->property("exponential").toBool() ? distanceToSlider(v)
                                                                  : int(std::lround(v)));
    }
    if (auto* dial = findChild<AngleDial*>(key + QStringLiteral(".dial"));
        dial && dial->isEnabled()) {
        const QSignalBlocker block(dial);
        dial->setAngle(v);
    }
}

void LayerStyleDialog::showEvent(QShowEvent* event)
{
    QDialog::showEvent(event);
    // Installed after runDialog's input blocker, so this filter runs first and
    // sees the canvas drag the blocker would otherwise swallow.
    qApp->installEventFilter(this);
}

void LayerStyleDialog::hideEvent(QHideEvent* event)
{
    qApp->removeEventFilter(this);
    dragging_ = false;
    QDialog::hideEvent(event);
}

bool LayerStyleDialog::eventFilter(QObject* watched, QEvent* event)
{
    const QEvent::Type type = event->type();
    if (type != QEvent::MouseButtonPress && type != QEvent::MouseMove
        && type != QEvent::MouseButtonRelease) {
        return QDialog::eventFilter(watched, event);
    }
    auto* mouse = static_cast<QMouseEvent*>(event);
    ImageView* canvas = canvasUnder(watched);
    if (!canvas || shadowKey().isEmpty()) {
        return QDialog::eventFilter(watched, event);
    }
    if (type == QEvent::MouseButtonPress && mouse->button() == Qt::LeftButton) {
        const QString key = shadowKey();
        const double distance = value(key + QStringLiteral(".distance"));
        const double angle = qDegreesToRadians(value(key + QStringLiteral(".angle")));
        dragOffset_ = QPointF(-distance * std::cos(angle), distance * std::sin(angle));
        dragStart_ = mouse->globalPosition();
        dragging_ = true;
        return true;
    }
    if (!dragging_) {
        return QDialog::eventFilter(watched, event);
    }
    if (type == QEvent::MouseButtonRelease) {
        dragging_ = false;
        return true;
    }
    const double zoom = canvas->zoom() > 0.0 ? canvas->zoom() : 1.0;
    setShadowOffset(dragOffset_ + (mouse->globalPosition() - dragStart_) / zoom);
    return true;
}

void LayerStyleDialog::addFixedPage(const QString& title, QWidget* page, const QString& key)
{
    // Blending Options is not an effect: always there, nothing to switch on.
    auto* item = new QListWidgetItem(title, list_);
    item->setFlags(item->flags() & ~Qt::ItemIsUserCheckable);
    pages_->addWidget(page);
    keys_.append(key);
}

void LayerStyleDialog::addEffect(const QString& key, const QString& title, QWidget* page)
{
    auto* item = new QListWidgetItem(title, list_);
    if (blendingOnly_) {
        // The compositor does not render group effects yet; keep the page
        // visible but inert so the Blending Options dialog still opens.
        item->setFlags(item->flags() & ~(Qt::ItemIsEnabled | Qt::ItemIsUserCheckable));
        item->setToolTip(tr("Group effects — not implemented yet"));
    } else {
        item->setFlags(item->flags() | Qt::ItemIsUserCheckable);
        const QSignalBlocker block(list_);
        item->setCheckState(value(enabledKey(key)) >= 0.5 ? Qt::Checked
                                                                     : Qt::Unchecked);
    }
    pages_->addWidget(page);
    keys_.append(key);
}

void LayerStyleDialog::onListChanged(QListWidgetItem* item)
{
    const QString key = enabledKey(keys_.value(list_->row(item)));
    if (!key.isEmpty() && (item->flags() & Qt::ItemIsUserCheckable)) {
        const bool on = item->checkState() == Qt::Checked;
        setValue(key, on ? 1.0 : 0.0);
        if (key == QLatin1String("bevel.edgeContourOn") || key == QLatin1String("bevel.textureOn")) {
            if (auto* box = pages_->findChild<QCheckBox*>(key)) box->setChecked(on);
        }
    }
    refreshFooter();
}

void LayerStyleDialog::accept()
{
    if (previewSession_ && view_) {
        previewSession_ = false;
        layer_style_end_preview(*view_, true, dirty_, tr("Layer Style"));
    } else if (dirty_ && view_) {
        layer_style_commit(*view_, tr("Layer Style"));
    }
    QDialog::accept();
}

void LayerStyleDialog::reject()
{
    if (previewSession_ && view_) {
        previewSession_ = false;
        layer_style_end_preview(*view_, false, dirty_, QString());
    } else if (dirty_ && view_) {
        layer_style_cancel(*view_);
    }
    dirty_ = false;
    QDialog::reject();
}

double LayerStyleDialog::value(const QString& key) const
{
    return view_ ? layer_style_value(*view_, path_, key) : 0.0;
}

void LayerStyleDialog::setValue(const QString& key, double v)
{
    if (view_ && layer_style_set(*view_, path_, key, v)) {
        dirty_ = true;
        const bool contour = key == QLatin1String("bevel.edgeContourOn");
        const bool texture = key == QLatin1String("bevel.textureOn");
        QString rowKey;
        if (contour || texture) {
            rowKey = contour ? QStringLiteral("@contour") : QStringLiteral("@texture");
            if (v >= 0.5) setValue(QStringLiteral("bevel.on"), 1.0);
        } else if (key.endsWith(QLatin1String(".on"))) {
            rowKey = key.chopped(3);
        }
        if (!rowKey.isEmpty()) {
            const int row = keys_.indexOf(rowKey);
            if (row >= 0) {
                const QSignalBlocker block(list_);
                list_->item(row)->setCheckState(v >= 0.5 ? Qt::Checked : Qt::Unchecked);
            }
        }
        refreshFooter();
    }
}

QString LayerStyleDialog::contourText(const QString& key) const
{
    return view_ ? layer_style_contour(*view_, path_, key) : QString();
}

bool LayerStyleDialog::setContourText(const QString& key, const QString& points)
{
    if (view_ && layer_style_set_contour(*view_, path_, key, points)) {
        dirty_ = true;
        return true;
    }
    return false;
}

void LayerStyleDialog::bindContour(ContourSwatch* swatch, const QString& key)
{
    swatch->setObjectName(key);
    swatch->setPointsText(contourText(key));
    connect(swatch, &QPushButton::clicked, this, [this, key, swatch] {
        ContourEditorDialog dialog(swatch->pointsText(), this);
        if (dialog.exec() == QDialog::Accepted) {
            const QString points = dialog.pointsText();
            if (points != swatch->pointsText() && setContourText(key, points)) {
                swatch->setPointsText(points);
            }
        }
    });
}

QString LayerStyleDialog::gradientText(const QString& key) const
{
    return view_ ? layer_style_gradient(*view_, path_, key) : QString();
}

bool LayerStyleDialog::setGradientText(const QString& key, const QString& stops)
{
    if (view_ && layer_style_set_gradient(*view_, path_, key, stops)) {
        dirty_ = true;
        return true;
    }
    return false;
}

// ------------------------------------------------------------------ binding --

void LayerStyleDialog::bindCheck(QCheckBox* box, const QString& key)
{
    box->setChecked(value(key) >= 0.5);
    connect(box, &QCheckBox::toggled, this,
            [this, key](bool on) { setValue(key, on ? 1.0 : 0.0); });
}

void LayerStyleDialog::bindChoice(QComboBox* combo, const QString& key)
{
    const double current = value(key);
    // A negative value (a file's own pattern, not a built-in one) selects none.
    if (std::isfinite(current)) {
        combo->setCurrentIndex(current < 0 ? -1
                                           : qBound(0, int(current + 0.5), combo->count() - 1));
    }
    connect(combo, &QComboBox::currentIndexChanged, this,
            [this, key](int index) { setValue(key, double(index)); });
}

void LayerStyleDialog::bindBlendMode(QComboBox* combo, const QString& key)
{
    const double current = value(key);
    const int currentEngine =
        std::isfinite(current) && current >= 0 ? int(current + 0.5) : -1;
    QVector<BlendEntry> entries = allowedBlendModes(view_);
    bool currentAllowed = false;
    if (currentEngine >= 0) {
        for (const BlendEntry& entry : entries) {
            if (blendModeIndex(entry.key) == currentEngine) {
                currentAllowed = true;
                break;
            }
        }
    }
    const bool appendCurrent = currentEngine >= 0 && currentEngine < blendModes().size()
                               && !currentAllowed;
    if (appendCurrent) {
        entries.append(blendModes().at(currentEngine));
    }
    for (const BlendEntry& entry : entries) {
        combo->addItem(entry.displayName(), blendModeIndex(entry.key));
    }
    if (appendCurrent) {
        if (auto* model = qobject_cast<QStandardItemModel*>(combo->model())) {
            if (auto* item = model->item(combo->count() - 1)) {
                item->setEnabled(false);
            }
        }
    }
    if (currentEngine >= 0) {
        const int index = combo->findData(currentEngine);
        if (index >= 0) {
            combo->setCurrentIndex(index);
        }
    }
    connect(combo, &QComboBox::currentIndexChanged, this, [this, key, combo](int index) {
        const QVariant data = combo->itemData(index);
        if (data.isValid()) {
            setValue(key, double(data.toInt()));
        }
    });
}

void LayerStyleDialog::bindColor(ColorSwatchWidget* button, const QString& key)
{
    button->setFixedSize(40, 20);
    paintSwatch(button, unpack(value(key)));
    connect(button, &QPushButton::clicked, this, [this, key, button] {
        const QColor picked = ColorPickerDialog::getColor(unpack(value(key)), this, tr("Color"));
        if (picked.isValid()) {
            setValue(key, pack(picked));
            paintSwatch(button, picked);
        }
    });
}

QWidget* LayerStyleDialog::colorButton(const QString& key)
{
    auto* button = new ColorSwatchWidget;
    button->setObjectName(key);
    bindColor(button, key);
    return button;
}

QWidget* LayerStyleDialog::sliderRow(const QString& key, int min, int max, const QString& suffix)
{
    auto* row = new QWidget;
    auto* layout = new QHBoxLayout(row);
    layout->setContentsMargins(0, 0, 0, 0);
    auto* slider = new JumpSlider(Qt::Horizontal, JumpSlider::PressMode::GrooveOnly);
    slider->setObjectName(key + QStringLiteral(".slider"));
    slider->setRange(min, max);
    auto* spin = new QSpinBox;
    spin->setObjectName(key);
    spin->setRange(min, max);
    spin->setSuffix(suffix);
    spin->setFixedWidth(80);
    const double start = value(key);
    const int v = std::isfinite(start) ? int(std::lround(start)) : min;
    slider->setValue(v);
    spin->setValue(v);
    // Two views of one number: each moves the other without re-writing it.
    connect(slider, &QSlider::valueChanged, this, [this, key, spin](int x) {
        const QSignalBlocker block(spin);
        spin->setValue(x);
        setValue(key, double(x));
    });
    connect(spin, &QSpinBox::valueChanged, this, [this, key, slider](int x) {
        const QSignalBlocker block(slider);
        slider->setValue(x);
        setValue(key, double(x));
    });
    layout->addWidget(slider, 1);
    layout->addWidget(spin);
    return row;
}

QWidget* LayerStyleDialog::distanceRow(const QString& key)
{
    auto* row = new QWidget;
    auto* layout = new QHBoxLayout(row);
    layout->setContentsMargins(0, 0, 0, 0);
    auto* slider = new JumpSlider(Qt::Horizontal, JumpSlider::PressMode::GrooveOnly);
    slider->setObjectName(key + QStringLiteral(".slider"));
    slider->setProperty("exponential", true);
    slider->setRange(0, kDistanceSteps);
    auto* spin = new QSpinBox;
    spin->setObjectName(key);
    spin->setRange(0, 30000);
    spin->setSuffix(tr(" px"));
    spin->setFixedWidth(80);
    const double start = value(key);
    const int v = std::isfinite(start) ? int(std::lround(start)) : 0;
    slider->setValue(distanceToSlider(v));
    spin->setValue(v);
    connect(slider, &QSlider::valueChanged, this, [this, key, spin](int position) {
        const int px = int(std::lround(sliderToDistance(position)));
        const QSignalBlocker block(spin);
        spin->setValue(px);
        setValue(key, double(px));
    });
    connect(spin, &QSpinBox::valueChanged, this, [this, key, slider](int px) {
        const QSignalBlocker block(slider);
        slider->setValue(distanceToSlider(px));
        setValue(key, double(px));
    });
    layout->addWidget(slider, 1);
    layout->addWidget(spin);
    return row;
}

QWidget* LayerStyleDialog::angleRow(const QString& key)
{
    auto* row = new QWidget;
    auto* layout = new QHBoxLayout(row);
    layout->setContentsMargins(0, 0, 0, 0);
    auto* dial = new AngleDial;
    dial->setObjectName(key + QStringLiteral(".dial"));
    auto* spin = new QSpinBox;
    spin->setObjectName(key);
    spin->setRange(-180, 180);
    spin->setSuffix(QStringLiteral("°"));
    spin->setFixedWidth(80);
    const double start = value(key);
    int v = std::isfinite(start) ? int(std::lround(start)) : 0;
    v = ((v % 360) + 360) % 360;
    if (v > 180) {
        v -= 360;
    }
    dial->setAngle(v);
    spin->setValue(v);
    // The dial wraps into [0, 360); CS6 shows the angle in (-180, 180].
    connect(dial, &AngleDial::angleChanged, this, [this, key, spin](double degrees) {
        const int x = int(std::lround(degrees > 180.0 ? degrees - 360.0 : degrees));
        const QSignalBlocker block(spin);
        spin->setValue(x);
        setValue(key, double(x));
    });
    connect(spin, &QSpinBox::valueChanged, this, [this, key, dial](int x) {
        const QSignalBlocker block(dial);
        dial->setAngle(x);
        setValue(key, double(x));
    });
    layout->addWidget(dial);
    layout->addWidget(spin);
    layout->addStretch();
    return row;
}

} // namespace pictura

#include "moc_layer_style_dialog.cpp"
