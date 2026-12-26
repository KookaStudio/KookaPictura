#include "properties_panel.h"

#include "api/document_bridge.h"
#include "canvas_ruler.h"
#include "commands.h"
#include "document_command.h"
#include "icons.h"
#include "properties_section.h"
#include "tools.h"

#include <QtCore/QCoreApplication>
#include <QtCore/QSignalBlocker>
#include <QtGui/QAction>
#include <QtGui/QPainter>
#include <QtGui/QStandardItemModel>
#include <QtWidgets/QComboBox>
#include <QtWidgets/QGridLayout>
#include <QtWidgets/QLabel>
#include <QtWidgets/QPushButton>
#include <QtWidgets/QSpinBox>
#include <QtWidgets/QToolButton>
#include <QtWidgets/QVBoxLayout>

#include <algorithm>

namespace pictura {

namespace {

// CS6's canvas ceiling (Canvas Size / New).
constexpr int kMaxCanvas = 300000;

struct ModeEntry {
    const char* key;
    const char* name;
};

// Image ▸ Mode's order; the keys are `image_mode`'s names.
constexpr ModeEntry kModes[] = {
    {"bitmap", QT_TRANSLATE_NOOP("PicturaUi", "Bitmap")},       {"grayscale", QT_TRANSLATE_NOOP("PicturaUi", "Grayscale")}, {"duotone", QT_TRANSLATE_NOOP("PicturaUi", "Duotone")},
    {"indexed", QT_TRANSLATE_NOOP("PicturaUi", "Indexed Color")}, {"rgb", QT_TRANSLATE_NOOP("PicturaUi", "RGB Color")},     {"cmyk", QT_TRANSLATE_NOOP("PicturaUi", "CMYK Color")},
    {"lab", QT_TRANSLATE_NOOP("PicturaUi", "Lab Color")},       {"multichannel", QT_TRANSLATE_NOOP("PicturaUi", "Multichannel")},
};

QSpinBox* canvasSpin(QWidget* parent, const QString& name)
{
    auto* spin = new QSpinBox(parent);
    spin->setObjectName(name);
    spin->setRange(1, kMaxCanvas);
    spin->setButtonSymbols(QAbstractSpinBox::NoButtons);
    spin->setFixedWidth(66);
    spin->setSuffix(QStringLiteral(" px"));
    spin->setKeyboardTracking(false);
    return spin;
}

void setItemEnabled(QComboBox* combo, int index, bool enabled)
{
    if (auto* model = qobject_cast<QStandardItemModel*>(combo->model())) {
        model->item(index)->setEnabled(enabled);
    }
}

class OrientationButton final : public QToolButton {
public:
    OrientationButton(QWidget* parent, bool portrait)
        : QToolButton(parent), portrait_(portrait)
    {
        setCheckable(true);
        setAutoRaise(true);
        setFixedSize(25, 25);
    }

private:
    void paintEvent(QPaintEvent* event) override
    {
        QToolButton::paintEvent(event);
        QPainter painter(this);
        painter.setPen(palette().buttonText().color());
        QRect page(QPoint(), portrait_ ? QSize(12, 16) : QSize(16, 12));
        page.moveCenter(rect().center());
        painter.drawRect(page);
        painter.setBrush(palette().buttonText());
        painter.drawEllipse(page.center() - QPoint(0, 2), 2, 2);
        painter.drawRoundedRect(QRect(page.center().x() - 3, page.bottom() - 4, 7, 4), 2, 2);
    }

    bool portrait_;
};

QGridLayout* addSection(QVBoxLayout* sections, const QString& title, const QString& name)
{
    auto* body = new QWidget(sections->parentWidget());
    body->setObjectName(QStringLiteral("propertiesSectionBody"));
    auto* header = sectionHeader(body->parentWidget(), title, name, body);
    sections->addWidget(sectionBand(body->parentWidget(), header));
    sections->addWidget(body);
    auto* grid = new QGridLayout(body);
    grid->setContentsMargins(10, 5, 8, 8);
    grid->setHorizontalSpacing(6);
    grid->setVerticalSpacing(5);
    return grid;
}

} // namespace

void PropertiesPanel::setGuideOptions(int rulerUnit, bool dashed)
{
    rulerUnits_->setCurrentIndex(rulerUnit);
    guideStyle_->setCurrentIndex(dashed ? 1 : 0);
}

void PropertiesPanel::setCommandRegistry(CommandRegistry* registry)
{
    registry_ = registry;
    for (auto* button : canvas_->findChildren<QAbstractButton*>()) {
        const auto id = button->property("documentCommand").toString();
        if (id.isEmpty()) continue;
        auto* action = registry ? registry->action(id) : nullptr;
        if (!action) {
            button->setEnabled(false);
            continue;
        }
        const auto sync = [button, action]() {
            button->setEnabled(action->isEnabled());
            button->setCheckable(action->isCheckable());
            button->setChecked(action->isChecked());
        };
        connect(action, &QAction::changed, button, sync);
        connect(button, &QAbstractButton::clicked, action, &QAction::trigger);
        sync();
    }
}

void PropertiesPanel::buildCanvas(QVBoxLayout* layout)
{
    canvas_ = new QWidget(this);
    canvas_->setObjectName(QStringLiteral("propertiesCanvas"));
    auto* section = new QVBoxLayout(canvas_);
    section->setContentsMargins(0, 0, 0, 0);
    section->setSpacing(0);
    auto* grid = addSection(section, tr("Canvas"), QStringLiteral("propertiesCanvasHeader"));
    auto* body = grid->parentWidget();

    link_ = new QToolButton(body);
    link_->setObjectName(QStringLiteral("propertiesCanvasLink"));
    link_->setIcon(icon(QStringLiteral("layers.link")));
    link_->setToolTip(QCoreApplication::translate("PicturaUi", "Link width and height"));
    link_->setCheckable(true);
    link_->setAutoRaise(true);
    width_ = canvasSpin(body, QStringLiteral("propertiesCanvasWidth"));
    height_ = canvasSpin(body, QStringLiteral("propertiesCanvasHeight"));

    mode_ = new QComboBox(body);
    mode_->setObjectName(QStringLiteral("propertiesCanvasMode"));
    for (const ModeEntry& entry : kModes) {
        mode_->addItem(QCoreApplication::translate("PicturaUi", entry.name), QLatin1String(entry.key));
    }
    depth_ = new QComboBox(body);
    depth_->setObjectName(QStringLiteral("propertiesCanvasDepth"));
    for (int bits : {1, 8, 16, 32}) {
        depth_->addItem(bits == 1 ? QCoreApplication::translate("PicturaUi", "1 Bit/Channel")
                                  : QCoreApplication::translate("PicturaUi", "%1 Bits/Channel").arg(bits),
                        bits);
    }

    grid->addWidget(link_, 0, 0, 2, 1, Qt::AlignVCenter);
    grid->addWidget(new QLabel(QStringLiteral("W"), body), 0, 1, Qt::AlignRight);
    grid->addWidget(width_, 0, 2);
    grid->addWidget(new QLabel(QStringLiteral("H"), body), 1, 1, Qt::AlignRight);
    grid->addWidget(height_, 1, 2);
    for (int row = 0; row < 2; ++row) {
        auto* origin = canvasSpin(body, row ? QStringLiteral("propertiesCanvasY")
                                            : QStringLiteral("propertiesCanvasX"));
        origin->setRange(0, 0);
        origin->setEnabled(false);
        origin->setToolTip(tr("The document canvas starts at the origin."));
        grid->addWidget(new QLabel(row ? QStringLiteral("Y") : QStringLiteral("X"), body), row, 3);
        grid->addWidget(origin, row, 4);
    }
    portrait_ = new OrientationButton(body, true);
    landscape_ = new OrientationButton(body, false);
    portrait_->setObjectName(QStringLiteral("propertiesPortrait"));
    landscape_->setObjectName(QStringLiteral("propertiesLandscape"));
    portrait_->setToolTip(tr("Resize canvas to portrait"));
    landscape_->setToolTip(tr("Resize canvas to landscape"));
    auto* orientation = new QHBoxLayout();
    orientation->setSpacing(1);
    for (auto* button : {portrait_, landscape_}) {
        orientation->addWidget(button);
        connect(button, &QToolButton::clicked, this, [this, button]() {
            const int w = width_->value();
            const int h = height_->value();
            if ((w < h) == (button == portrait_)) {
                button->setChecked(true);
                return;
            }
            {
                const QSignalBlocker blockWidth(width_);
                const QSignalBlocker blockHeight(height_);
                width_->setValue(h);
                height_->setValue(w);
            }
            applyCanvasSize();
        });
    }
    orientation->addStretch();
    grid->addLayout(orientation, 2, 2, 1, 3);
    resolution_ = new QLabel(body);
    resolution_->setObjectName(QStringLiteral("propertiesCanvasResolution"));
    grid->addWidget(resolution_, 3, 2, 1, 3);
    grid->addWidget(new QLabel(tr("Mode"), body), 4, 0, 1, 2, Qt::AlignRight);
    grid->addWidget(mode_, 4, 2, 1, 3);
    grid->addWidget(depth_, 5, 2, 1, 3);
    auto* fill = new QComboBox(body);
    fill->addItem(tr("Transparent"));
    fill->setEnabled(false);
    fill->setToolTip(tr("Canvas Size determines the fill for added pixels."));
    grid->addWidget(new QLabel(tr("Fill"), body), 6, 0, 1, 2, Qt::AlignRight);
    grid->addWidget(fill, 6, 2, 1, 3);
    grid->setColumnStretch(5, 1);

    const auto toggle = [](QGridLayout* row, int column, const char* id, const QString& iconId,
                           const QString& tip) {
        auto* button = new QToolButton(row->parentWidget());
        button->setObjectName(QString::fromLatin1(id));
        button->setProperty("documentCommand", QString::fromLatin1(id));
        button->setIcon(icon(iconId));
        button->setIconSize(QSize(18, 18));
        button->setAutoRaise(true);
        button->setToolTip(tip);
        row->addWidget(button, 0, column);
    };
    auto* rulers = addSection(section, tr("Rulers && Grids"), QStringLiteral("propertiesRulersHeader"));
    toggle(rulers, 0, command_ids::ViewRulers, QStringLiteral("tool.ruler"), tr("Rulers"));
    toggle(rulers, 1, command_ids::ViewShowGrid, QStringLiteral("crop.overlay.grid"), tr("Grid"));
    toggle(rulers, 2, command_ids::ViewShowPixelGrid, QStringLiteral("layers.lockAlpha"), tr("Pixel Grid"));
    rulerUnits_ = new QComboBox(rulers->parentWidget());
    rulerUnits_->setObjectName(QStringLiteral("propertiesRulerUnits"));
    for (int i = 0; i < kRulerUnitCount; ++i) {
        rulerUnits_->addItem(tr(rulerUnitName(RulerUnit(i)).toUtf8().constData()));
    }
    rulers->addWidget(rulerUnits_, 0, 3);
    rulers->setColumnStretch(4, 1);
    connect(rulerUnits_, &QComboBox::activated, this, &PropertiesPanel::rulerUnitRequested);

    auto* guides = addSection(section, tr("Guides"), QStringLiteral("propertiesGuidesHeader"));
    toggle(guides, 0, command_ids::ViewShowGuides, QStringLiteral("crop.overlay.ruleOfThirds"), tr("Guides"));
    toggle(guides, 1, command_ids::ViewLockGuides, QStringLiteral("layers.lockAll"), tr("Lock Guides"));
    toggle(guides, 2, command_ids::ViewShowSmartGuides, QStringLiteral("layers.lockPosition"), tr("Smart Guides"));
    guideStyle_ = new QComboBox(guides->parentWidget());
    guideStyle_->setObjectName(QStringLiteral("propertiesGuideStyle"));
    guideStyle_->addItems({tr("Lines"), tr("Dashed Lines")});
    guides->addWidget(guideStyle_, 0, 3);
    guides->setColumnStretch(4, 1);
    connect(guideStyle_, &QComboBox::activated, this, [this](int i) { emit guideStyleRequested(i == 1); });

    auto* actions = addSection(section, tr("Quick Actions"), QStringLiteral("propertiesDocumentActionsHeader"));
    const auto action = [actions](int row, int column, const QString& label, const char* id) {
        auto* button = new QPushButton(label, actions->parentWidget());
        button->setObjectName(QString::fromLatin1(id));
        button->setFixedWidth(95);
        button->setProperty("documentCommand", QString::fromLatin1(id));
        actions->addWidget(button, row, column);
    };
    action(0, 0, tr("Image Size"), command_ids::ImageImageSize);
    crop_ = new QPushButton(tr("Crop"), actions->parentWidget());
    crop_->setObjectName(QStringLiteral("propertiesCrop"));
    crop_->setFixedWidth(95);
    actions->addWidget(crop_, 0, 1);
    connect(crop_, &QPushButton::clicked, this, [this]() {
        if (tools_) tools_->setActiveTool(ToolId::Crop);
    });
    action(1, 0, tr("Trim"), command_ids::ImageTrim);
    action(1, 1, tr("Rotate"), command_ids::ImageRotateArbitrary);
    actions->setColumnStretch(2, 1);
    layout->addWidget(canvas_);

    // A linked edit keeps the document's aspect; the other field follows as
    // the user types, and Enter or leaving the field resizes.
    connect(width_, &QSpinBox::valueChanged, this, [this](int w) {
        if (link_->isChecked() && view_ && view_->document_width() > 0) {
            const QSignalBlocker block(height_);
            height_->setValue(std::max(
                1, qRound(double(w) * view_->document_height() / view_->document_width())));
        }
    });
    connect(height_, &QSpinBox::valueChanged, this, [this](int h) {
        if (link_->isChecked() && view_ && view_->document_height() > 0) {
            const QSignalBlocker block(width_);
            width_->setValue(std::max(
                1, qRound(double(h) * view_->document_width() / view_->document_height())));
        }
    });
    connect(width_, &QSpinBox::editingFinished, this, &PropertiesPanel::applyCanvasSize);
    connect(height_, &QSpinBox::editingFinished, this, &PropertiesPanel::applyCanvasSize);
    connect(mode_, &QComboBox::activated, this,
            [this](int index) { emit modeRequested(mode_->itemData(index).toString()); });
    connect(depth_, &QComboBox::activated, this,
            [this](int index) { emit depthRequested(depth_->itemData(index).toInt()); });
}

void PropertiesPanel::applyCanvasSize()
{
    if (!view_ || !view_->has_document()) {
        return;
    }
    const int w = width_->value();
    const int h = height_->value();
    if (w == view_->document_width() && h == view_->document_height()) {
        return;
    }
    PictureView* view = view_;
    runDocumentCommand(window(), *view, tr("Canvas Size"),
                       [view, w, h] { view->resize_canvas(QStringLiteral("center"), w, h); });
    refresh();
}

void PropertiesPanel::refreshCanvas()
{
    // A field being typed into keeps its text until the edit finishes.
    if (!width_->hasFocus()) {
        const QSignalBlocker block(width_);
        width_->setValue(view_->document_width());
    }
    if (!height_->hasFocus()) {
        const QSignalBlocker block(height_);
        height_->setValue(view_->document_height());
    }
    resolution_->setText(QCoreApplication::translate("PicturaUi", "Resolution: %1").arg(image_resolution(*view_)));

    const QString mode = image_mode(*view_);
    for (int i = 0; i < mode_->count(); ++i) {
        const QString key = mode_->itemData(i).toString();
        setItemEnabled(mode_, i, key == mode || image_mode_available(*view_, key));
        if (key == mode) {
            mode_->setCurrentIndex(i);
        }
    }
    const int bits = image_depth_bits(*view_);
    for (int i = 0; i < depth_->count(); ++i) {
        const int value = depth_->itemData(i).toInt();
        setItemEnabled(depth_, i, value == bits || image_depth_available(*view_, value));
        if (value == bits) {
            depth_->setCurrentIndex(i);
        }
    }
    portrait_->setChecked(view_->document_width() < view_->document_height());
    landscape_->setChecked(view_->document_width() > view_->document_height());
    portrait_->setEnabled(view_->document_width() != view_->document_height());
    landscape_->setEnabled(portrait_->isEnabled());
    crop_->setEnabled(tools_ && toolAllowedForDocument(ToolId::Crop, view_));
    canvas_->show();
}

} // namespace pictura
