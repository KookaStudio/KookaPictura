#include "info_panel.h"
#include "localization.h"
#include "status_readouts.h"

#include "api/selection_api.h"
#include "color_models.h"
#include "icons.h"

#include "api/document_bridge.h"
#include "api/layers_api.h"
#include "api/layers_bridge.h"
#include "api/paint_bridge.h"
#include "api/engine_bridge.h"
#include "api/transform_api.h"

#include <QtCore/QEvent>
#include <QtCore/QPair>
#include <QtCore/QStringList>
#include <QtCore/QtGlobal>
#include <QtGui/QAction>
#include <QtGui/QColor>
#include <QtGui/QFont>
#include <QtGui/QScreen>
#include <QtGui/QResizeEvent>
#include <QtWidgets/QApplication>
#include <QtWidgets/QGridLayout>
#include <QtWidgets/QLabel>
#include <QtWidgets/QMenu>
#include <QtWidgets/QScrollArea>
#include <QtWidgets/QToolButton>
#include <QtWidgets/QVBoxLayout>
#include <QtWidgets/QWidget>

#include <cmath>
#include <cstdint>

namespace pictura {

namespace {

// The CMYK readout's four whole percentages, through the working profile.
QVector<int> cmykPercents(const QColor& color)
{
    const CmykPercent inks = rgbToCmyk(color);
    return {int(std::lround(inks.c)), int(std::lround(inks.m)), int(std::lround(inks.y)),
            int(std::lround(inks.k))};
}

QString capitaliseFirst(QString text)
{
    for (int i = 0; i < text.size(); ++i) {
        if (text.at(i).isLetter()) {
            text[i] = text.at(i).toUpper();
            break;
        }
    }
    return text;
}

QString fileSizeText(double bytes)
{
    if (!(bytes > 0.0)) {
        return QStringLiteral("—");
    }
    constexpr double kMiB = 1024.0 * 1024.0;
    if (bytes >= kMiB) {
        return uiNumericLocale().toString(bytes / kMiB, 'f', 1) + QLatin1Char('M');
    }
    return uiNumericLocale().toString(bytes / 1024.0, 'f', 1) + QLatin1Char('K');
}

QString colourModeText(const QString& mode)
{
    if (mode == QLatin1String("rgb")) return QStringLiteral("RGB");
    if (mode == QLatin1String("grayscale")) return QStringLiteral("Grayscale");
    if (mode == QLatin1String("cmyk")) return QStringLiteral("CMYK");
    if (mode == QLatin1String("lab")) return QStringLiteral("Lab");
    if (mode == QLatin1String("bitmap")) return QStringLiteral("Bitmap");
    if (mode == QLatin1String("indexed")) return QStringLiteral("Indexed");
    if (mode == QLatin1String("duotone")) return QStringLiteral("Duotone");
    if (mode == QLatin1String("multichannel")) return QStringLiteral("Multichannel");
    return mode.isEmpty() ? QStringLiteral("—") : mode;
}

QStringList colourChannelNames(const QString& mode)
{
    if (mode == QLatin1String("grayscale")) return {QStringLiteral("Gray")};
    if (mode == QLatin1String("cmyk")) {
        return {QStringLiteral("C"), QStringLiteral("M"), QStringLiteral("Y"), QStringLiteral("K")};
    }
    if (mode == QLatin1String("lab")) {
        return {QStringLiteral("L"), QStringLiteral("a"), QStringLiteral("b")};
    }
    if (mode == QLatin1String("bitmap")) return {QStringLiteral("Bitmap")};
    if (mode == QLatin1String("indexed")) return {QStringLiteral("Indexed")};
    if (mode == QLatin1String("duotone")) return {QStringLiteral("Duotone")};
    if (mode == QLatin1String("multichannel")) {
        return {QStringLiteral("Channel 1"), QStringLiteral("Channel 2"), QStringLiteral("Channel 3")};
    }
    return {QStringLiteral("R"), QStringLiteral("G"), QStringLiteral("B")};
}

QString layerTypeText(const pictura::layers_api::LayerRow& row)
{
    if (row.kind == QLatin1String("group")) return QStringLiteral("Group");
    if (row.kind == QLatin1String("background")) return QStringLiteral("Background");
    if (row.kind == QLatin1String("type")) return QStringLiteral("Type");
    if (row.shape) return QStringLiteral("Shape");
    if (row.hasAdjustment) return QStringLiteral("Adjustment");
    if (row.smartObject) return QStringLiteral("Smart Object");
    if (row.kind == QLatin1String("pixel")) return QStringLiteral("Pixel");
    return row.kind;
}

// The panel content scrolls inside its dock so the taller detail rows never
// force the panel column's minimum height.
class InfoScrollArea : public QScrollArea {
public:
    explicit InfoScrollArea(QWidget* parent = nullptr)
        : QScrollArea(parent)
    {
    }
    QSize minimumSizeHint() const override { return QSize(0, 0); }
};

} // namespace

InfoPanel::InfoPanel(QWidget* parent)
    : QWidget(parent)
{
    auto* outer = new QVBoxLayout(this);
    outer->setContentsMargins(4, 4, 4, 4);
    outer->setSpacing(0);
    auto* scroll = new InfoScrollArea(this);
    scroll->setObjectName(QStringLiteral("infoScroll"));
    scroll->setWidgetResizable(true);
    scroll->setFrameShape(QFrame::NoFrame);
    scroll->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    outer->addWidget(scroll);
    contentWidget_ = new QWidget(scroll);
    auto* content = new QVBoxLayout(contentWidget_);
    content->setContentsMargins(0, 0, 0, 0);
    content->setSpacing(4);
    scroll->setWidget(contentWidget_);

    int baseFontPx = QApplication::font().pixelSize();
    if (baseFontPx <= 0) {
        baseFontPx = 12;
    }
    QFont detailFont = font();
    detailFont.setPixelSize(baseFontPx - 2);

    grid_ = new QGridLayout;
    grid_->setContentsMargins(0, 0, 0, 0);
    grid_->setHorizontalSpacing(0);
    grid_->setVerticalSpacing(0);
    grid_->setColumnStretch(0, 1);
    grid_->setColumnStretch(1, 1);
    content->addLayout(grid_);

    topLeft_ = addReadout(grid_, 0, 0,
                          {QStringLiteral("R"), QStringLiteral("G"), QStringLiteral("B")},
                          QStringLiteral("tool.eyedropper"), QStringLiteral("8-bit"),
                          MenuKind::Color);
    topLeft_->colorMode = ColorReadout::ActualColor;
    topRight_ = addReadout(grid_, 0, 1,
                           {QStringLiteral("C"), QStringLiteral("M"), QStringLiteral("Y"),
                            QStringLiteral("K")},
                           QStringLiteral("tool.eyedropper"), QStringLiteral("8-bit"),
                           MenuKind::Color);
    topRight_->colorMode = ColorReadout::Cmyk;
    position_ = addReadout(grid_, 1, 0, {QStringLiteral("X"), QStringLiteral("Y")},
                           QStringLiteral("info.crosshair"), QString(), MenuKind::Unit);
    size_ = addReadout(grid_, 1, 1, {QStringLiteral("W"), QStringLiteral("H")},
                       QStringLiteral("info.bounds"), QString(), MenuKind::None);

    auto* rule = new QWidget(this);
    rule->setObjectName(QStringLiteral("infoRule"));
    rule->setAttribute(Qt::WA_StyledBackground, true);
    rule->setFixedHeight(1);
    content->addWidget(rule);

    docLabel_ = new QLabel(this);
    docLabel_->setObjectName(QStringLiteral("infoDocSize"));
    content->addWidget(docLabel_);

    docDetailsLabel_ = new QLabel(this);
    docDetailsLabel_->setObjectName(QStringLiteral("infoDocumentDetails"));
    docDetailsLabel_->setTextFormat(Qt::PlainText);
    docDetailsLabel_->setWordWrap(true);
    docDetailsLabel_->setFont(detailFont);
    content->addWidget(docDetailsLabel_);

    if (edition_is_extended()) {
        scaleLabel_ = new QLabel(this);
        scaleLabel_->setObjectName(QStringLiteral("infoMeasurementScale"));
        scaleLabel_->setTextFormat(Qt::PlainText);
        scaleLabel_->hide();
        content->addWidget(scaleLabel_);
    }

    samplerGrid_ = new QGridLayout;
    samplerGrid_->setContentsMargins(0, 0, 0, 0);
    samplerGrid_->setSpacing(0);
    samplerGrid_->setColumnStretch(0, 1);
    samplerGrid_->setColumnStretch(1, 1);
    content->addLayout(samplerGrid_);
    for (int i = 0; i < 4; ++i) {
        samplers_[i] = addReadout(samplerGrid_, i / 2, i % 2,
                                  {QStringLiteral("R"), QStringLiteral("G"), QStringLiteral("B")},
                                  QStringLiteral("tool.eyedropper"), QStringLiteral("8-bit"),
                                  MenuKind::Sampler);
        samplers_[i]->colorMode = ColorReadout::Rgb;
        samplers_[i]->widget->setProperty("samplerNumber", i + 1);
        samplers_[i]->widget->setSizePolicy(QSizePolicy::Ignored, QSizePolicy::Preferred);
        samplers_[i]->widget->hide();
    }

    layerInfoLabel_ = new QLabel(this);
    layerInfoLabel_->setObjectName(QStringLiteral("infoLayerDetails"));
    layerInfoLabel_->setTextFormat(Qt::PlainText);
    layerInfoLabel_->setWordWrap(true);
    layerInfoLabel_->setFont(detailFont);
    content->addWidget(layerInfoLabel_);

    layerPixelLabel_ = new QLabel(this);
    layerPixelLabel_->setObjectName(QStringLiteral("infoLayerPixel"));
    layerPixelLabel_->setTextFormat(Qt::PlainText);
    layerPixelLabel_->setWordWrap(true);
    layerPixelLabel_->setFont(detailFont);
    content->addWidget(layerPixelLabel_);

    toolLabel_ = new QLabel(this);
    toolLabel_->setTextFormat(Qt::PlainText);
    toolLabel_->setObjectName(QStringLiteral("infoTool"));
    toolLabel_->setWordWrap(true);
    toolLabel_->setAlignment(Qt::AlignLeft | Qt::AlignTop);
    toolLabel_->setFont(detailFont);
    content->addWidget(toolLabel_);

    // The readouts keep their natural height: a trailing stretch absorbs the
    // panel's leftover space instead of the top row flex-growing into it.
    content->addStretch(1);

    refresh();
}

InfoPanel::~InfoPanel()
{
    delete topLeft_;
    delete topRight_;
    delete position_;
    delete size_;
    for (auto* sampler : samplers_) delete sampler;
}

InfoPanel::Readout* InfoPanel::addReadout(QGridLayout* grid, int row, int column,
                                          const QStringList& keys, const QString& iconId,
                                          const QString& footer, MenuKind menu)
{
    auto* block = new QWidget(this);
    block->setObjectName(QStringLiteral("infoBlock"));
    block->setAttribute(Qt::WA_StyledBackground, true);
    // The readout grid draws only its inner cross (styled in theme.cpp), so the
    // last column/row keeps no outer line. ponytail: fixed 2x2 grid.
    block->setProperty("gridRight", column == 0);
    block->setProperty("gridBottom", row == 0);
    auto* layout = new QGridLayout(block);
    layout->setContentsMargins(4, 3, 4, 3);
    layout->setHorizontalSpacing(4);
    layout->setVerticalSpacing(1);

    auto* readout = new Readout;
    readout->widget = block;

    readout->button = new QToolButton(block);
    readout->button->setIcon(pictura::icon(iconId));
    readout->button->setIconSize(QSize(14, 14));
    readout->button->setAutoRaise(true);
    readout->button->setCursor(pictura::cursor(Qt::PointingHandCursor));
    layout->addWidget(readout->button, 0, 0, 1, 1, Qt::AlignTop);

    auto* keysHost = new QWidget(block);
    auto* valuesHost = new QWidget(block);
    readout->keysHost = new QGridLayout(keysHost);
    readout->valuesHost = new QVBoxLayout(valuesHost);
    readout->keysHost->setContentsMargins(0, 0, 0, 0);
    readout->keysHost->setHorizontalSpacing(4);
    readout->keysHost->setVerticalSpacing(1);
    readout->valuesHost->setContentsMargins(0, 0, 0, 0);
    readout->valuesHost->setSpacing(1);
    layout->addWidget(keysHost, 0, 1);
    layout->addWidget(valuesHost, 0, 2);
    layout->setColumnStretch(2, 1);

    if (!footer.isEmpty()) {
        readout->footer = new QLabel(footer, block);
        readout->footer->setObjectName(QStringLiteral("infoFooter"));
        readout->footer->setAlignment(Qt::AlignLeft | Qt::AlignBottom);
        // Keys live in keysHost's own rows, so the footer goes in block row 1;
        // the stretch pins it to the block's bottom whatever the key count is.
        layout->addWidget(readout->footer, 1, 1, 1, 2);
        layout->setRowStretch(1, 1);
    }

    if (menu == MenuKind::Sampler) {
        readout->position = new QLabel(block);
        readout->position->setObjectName(QStringLiteral("infoSamplerPosition"));
        layout->addWidget(readout->position, 2, 0, 1, 3);
    }
    rebuildRows(readout, keys);

    if (menu != MenuKind::None) {
        auto* m = new QMenu(readout->button);
        m->installEventFilter(this);
        if (menu == MenuKind::Color || menu == MenuKind::Sampler) {
            const QList<QPair<QString, ColorReadout>> options = {
                {QStringLiteral("Actual Color"), ColorReadout::ActualColor},
                {QStringLiteral("Proof Color"), ColorReadout::ProofColor},
                {QStringLiteral("Grayscale"), ColorReadout::Grayscale},
                {QStringLiteral("RGB"), ColorReadout::Rgb},
                {QStringLiteral("HSB"), ColorReadout::Hsb},
                {QStringLiteral("CMYK"), ColorReadout::Cmyk},
                {QStringLiteral("Lab"), ColorReadout::Lab},
                {QStringLiteral("Total Ink"), ColorReadout::TotalInk},
                {QStringLiteral("Opacity"), ColorReadout::Opacity},
            };
            const int separatorAt[] = {2, 7};
            int nextSeparator = 0;
            for (int i = 0; i < options.size(); ++i) {
                if (nextSeparator < 2 && i == separatorAt[nextSeparator]) {
                    m->addSeparator();
                    ++nextSeparator;
                }
                const auto& option = options.at(i);
                if (menu == MenuKind::Sampler
                    && (option.second == ColorReadout::ProofColor || option.second == ColorReadout::Opacity)) continue;
                QAction* action = m->addAction(option.first);
                action->setCheckable(true);
                action->setData(int(option.second));
                connect(action, &QAction::triggered, this,
                        [this, readout, mode = option.second] { applyColorMode(readout, mode); });
            }
            m->addSeparator();
            for (const int bits : {8, 16, 32}) {
                QAction* action = m->addAction(QCoreApplication::translate("PicturaUi", "%1-bit").arg(bits));
                action->setCheckable(true);
                action->setData(-bits);
                connect(action, &QAction::triggered, this,
                        [this, readout, bits] { setBitDepth(readout, bits); });
            }
            connect(m, &QMenu::aboutToShow, this, [readout, m] {
                for (QAction* action : m->actions()) {
                    if (action->isSeparator()) {
                        continue;
                    }
                    const int data = action->data().toInt();
                    action->setChecked(data < 0 ? -data == readout->bits
                                                : data == int(readout->colorMode));
                }
            });
        } else {
            const QList<QPair<QString, MeasureUnit>> options = {
                {QStringLiteral("Pixels"), MeasureUnit::Pixels},
                {QStringLiteral("Inches"), MeasureUnit::Inches},
                {QStringLiteral("Centimeters"), MeasureUnit::Centimeters},
                {QStringLiteral("Millimeters"), MeasureUnit::Millimeters},
                {QStringLiteral("Points"), MeasureUnit::Points},
                {QStringLiteral("Picas"), MeasureUnit::Picas},
                {QStringLiteral("Percent"), MeasureUnit::Percent},
            };
            for (const auto& option : options) {
                QAction* action = m->addAction(option.first);
                action->setCheckable(true);
                action->setData(int(option.second));
                connect(action, &QAction::triggered, this,
                        [this, readout, unit = option.second] { applyUnit(readout, unit); });
            }
            connect(m, &QMenu::aboutToShow, this, [readout, m] {
                for (QAction* action : m->actions()) {
                    action->setChecked(action->data().toInt() == int(readout->unit));
                }
            });
        }
        readout->button->setMenu(m);
        readout->button->setPopupMode(QToolButton::InstantPopup);
    }

    grid->addWidget(block, row, column);
    return readout;
}

// QToolButton drops its menu below the icon (or above when out of room), in
// front of the readout; open ours beside the button so the icon stays visible.
// ponytail: LTR and one screen only; flip the sides for RTL or fall through to
// a neighbouring screen's geometry if placement ever matters beyond that.
bool InfoPanel::eventFilter(QObject* watched, QEvent* event)
{
    if (event->type() == QEvent::Show) {
        if (auto* menu = qobject_cast<QMenu*>(watched)) {
            if (auto* button = qobject_cast<QToolButton*>(menu->parentWidget())) {
                // Polish and resize before measuring: on the first show the menu
                // is not yet laid out, so its raw size hint clips the items.
                menu->ensurePolished();
                menu->adjustSize();
                if (QScreen* screen = button->screen()) {
                    const QSize menuSize = menu->sizeHint();
                    const QRect area = screen->availableGeometry();
                    const QPoint buttonTopLeft = button->mapToGlobal(QPoint(0, 0));
                    QPoint pos = buttonTopLeft + QPoint(button->width() + 1, 0);
                    if (pos.x() + menuSize.width() > area.right() + 1) {
                        pos.setX(buttonTopLeft.x() - 1 - menuSize.width());
                    }
                    // Neither side fits: keep QToolButton's own placement.
                    if (pos.x() >= area.left() && pos.x() + menuSize.width() <= area.right() + 1) {
                        const int maxY = qMax(area.top(), area.bottom() - menuSize.height() + 1);
                        menu->move(QPoint(pos.x(), qBound(area.top(), pos.y(), maxY)));
                    }
                }
            }
        }
    }
    return QWidget::eventFilter(watched, event);
}

void InfoPanel::rebuildRows(Readout* readout, const QStringList& keys)
{
    while (QLayoutItem* item = readout->keysHost->takeAt(0)) {
        delete item->widget();
        delete item;
    }
    while (QLayoutItem* item = readout->valuesHost->takeAt(0)) {
        delete item->widget();
        delete item;
    }
    readout->values.clear();
    readout->keyNames = keys;
    for (int i = 0; i < keys.size(); ++i) {
        const QString& key = keys.at(i);
        // Left-aligned keys in their own column, the ":" right-aligned in a
        // second one: proportional fonts otherwise stagger both.
        auto* keyLabel = new QLabel(key, readout->widget);
        keyLabel->setObjectName(QStringLiteral("infoKey"));
        keyLabel->setAlignment(Qt::AlignLeft | Qt::AlignVCenter);
        auto* colonLabel = new QLabel(QStringLiteral(":"), readout->widget);
        colonLabel->setObjectName(QStringLiteral("infoKey"));
        colonLabel->setAlignment(Qt::AlignRight | Qt::AlignVCenter);
        auto* valueLabel = new QLabel(readout->widget);
        valueLabel->setObjectName(QStringLiteral("infoValue"));
        valueLabel->setAlignment(Qt::AlignLeft | Qt::AlignVCenter);
        valueLabel->setMinimumWidth(26);
        readout->keysHost->addWidget(keyLabel, i, 0);
        readout->keysHost->addWidget(colonLabel, i, 1);
        readout->valuesHost->addWidget(valueLabel);
        readout->values.append(valueLabel);
    }
}

void InfoPanel::setValues(Readout* readout, const QStringList& values)
{
    if (!readout) {
        return;
    }
    for (int i = 0; i < readout->values.size(); ++i) {
        readout->values.at(i)->setText(i < values.size() ? values.at(i) : QString());
    }
}

void InfoPanel::applyColorMode(Readout* readout, ColorReadout mode)
{
    readout->colorMode = mode;
    QStringList keys;
    switch (mode) {
    case ColorReadout::ActualColor:
    case ColorReadout::ProofColor:
    case ColorReadout::Rgb:
        keys << QStringLiteral("R") << QStringLiteral("G") << QStringLiteral("B");
        break;
    case ColorReadout::Grayscale:
        keys << QStringLiteral("K");
        break;
    case ColorReadout::Hsb:
        keys << QStringLiteral("H") << QStringLiteral("S") << QStringLiteral("B");
        break;
    case ColorReadout::Cmyk:
        keys << QStringLiteral("C") << QStringLiteral("M") << QStringLiteral("Y")
             << QStringLiteral("K");
        break;
    case ColorReadout::Lab:
        keys << QStringLiteral("L") << QStringLiteral("a") << QStringLiteral("b");
        break;
    case ColorReadout::TotalInk:
        keys << QStringLiteral("Ink");
        break;
    case ColorReadout::Opacity:
        keys << QStringLiteral("Op");
        break;
    }
    rebuildRows(readout, keys);
    refresh();
}

void InfoPanel::applyUnit(Readout* readout, MeasureUnit unit)
{
    readout->unit = unit;
    (readout == position_ ? size_ : position_)->unit = unit;
    refresh();
}

void InfoPanel::setBitDepth(Readout* readout, int bits)
{
    readout->bits = bits;
    if (readout->footer) {
        readout->footer->setText(QCoreApplication::translate("PicturaUi", "%1-bit").arg(bits));
    }
    refresh();
}

void InfoPanel::refreshColorBlock(Readout* readout, const QColor& color)
{
    const int bits = readout->bits;
    switch (readout->colorMode) {
    // ponytail: no proofing engine; Proof Color reads the same sRGB values as Actual Color.
    case ColorReadout::ActualColor:
    case ColorReadout::ProofColor:
        setValues(readout, {formatChannel(color.red(), bits), formatChannel(color.green(), bits),
                            formatChannel(color.blue(), bits)});
        break;
    case ColorReadout::Grayscale:
        setValues(readout, {formatChannel(qGray(color.rgb()), bits)});
        break;
    case ColorReadout::Rgb:
        setValues(readout, {formatChannel(color.red(), bits), formatChannel(color.green(), bits),
                            formatChannel(color.blue(), bits)});
        break;
    case ColorReadout::Hsb: {
        const int hue = color.hue() < 0 ? 0 : color.hue();
        setValues(readout, {uiNumericLocale().toString(hue),
                            uiNumericLocale().toString(qRound(color.saturationF() * 100.0)),
                            uiNumericLocale().toString(qRound(color.valueF() * 100.0))});
        break;
    }
    case ColorReadout::Cmyk: {
        const QVector<int> cmyk = cmykPercents(color);
        setValues(readout, {uiNumericLocale().toString(cmyk[0]), uiNumericLocale().toString(cmyk[1]),
                            uiNumericLocale().toString(cmyk[2]), uiNumericLocale().toString(cmyk[3])});
        break;
    }
    case ColorReadout::Lab: {
        double l = 0.0;
        double a = 0.0;
        double b = 0.0;
        rgbToLab(color, &l, &a, &b);
        setValues(readout, {uiNumericLocale().toString(qRound(l)), uiNumericLocale().toString(qRound(a)),
                            uiNumericLocale().toString(qRound(b))});
        break;
    }
    case ColorReadout::TotalInk: {
        const QVector<int> cmyk = cmykPercents(color);
        const int total = cmyk[0] + cmyk[1] + cmyk[2] + cmyk[3];
        setValues(readout, {uiNumericLocale().toString(total)});
        break;
    }
    case ColorReadout::Opacity: {
        const int opacity = view_ ? active_layer_opacity(*view_) : -1;
        setValues(readout, opacity >= 0
                               ? QStringList{uiNumericLocale().toString(qRound(opacity / 255.0 * 100.0))}
                               : QStringList{});
        break;
    }
    }
}

// The legacy readout scales the 8-bit sample. Native HDR cursor values take the scene path.
QString InfoPanel::formatChannel(int value, int bits) const
{
    switch (bits) {
    case 16:
        return uiNumericLocale().toString(value * 257);
    case 32:
        return uiNumericLocale().toString(value / 255.0, 'f', 3);
    default:
        return uiNumericLocale().toString(value);
    }
}

QString InfoPanel::formatMeasure(double value, MeasureUnit unit, double percentBase) const
{
    const double ppi = view_ ? document_ppi(*view_) : 72.0;
    const double resolution = ppi > 0.0 ? ppi : 72.0;
    switch (unit) {
    case MeasureUnit::Pixels:
        return uiNumericLocale().toString(qRound(value));
    case MeasureUnit::Inches:
        return uiNumericLocale().toString(value / resolution, 'f', 2);
    case MeasureUnit::Centimeters:
        return uiNumericLocale().toString(value / resolution * 2.54, 'f', 2);
    case MeasureUnit::Millimeters:
        return uiNumericLocale().toString(value / resolution * 25.4, 'f', 2);
    case MeasureUnit::Points:
        return uiNumericLocale().toString(value / resolution * 72.0, 'f', 2);
    case MeasureUnit::Picas:
        return uiNumericLocale().toString(value / resolution * 6.0, 'f', 2);
    case MeasureUnit::Percent:
        return percentBase > 0.0 ? uiNumericLocale().toString(value / percentBase * 100.0, 'f', 2)
                                 : QString();
    }
    return QString();
}

QString InfoPanel::blockText(const Readout* readout) const
{
    QStringList parts;
    for (int i = 0; i < readout->values.size(); ++i) {
        const QString key = i < readout->keyNames.size() ? readout->keyNames.at(i) : QString();
        parts << QStringLiteral("%1 : %2").arg(key, readout->values.at(i)->text());
    }
    return parts.join(QStringLiteral("  "));
}

QString InfoPanel::colorModeName(ColorReadout mode) const
{
    switch (mode) {
    case ColorReadout::ActualColor:
        return QStringLiteral("Actual Color");
    case ColorReadout::ProofColor:
        return QStringLiteral("Proof Color");
    case ColorReadout::Grayscale:
        return QStringLiteral("Grayscale");
    case ColorReadout::Rgb:
        return QStringLiteral("RGB");
    case ColorReadout::Hsb:
        return QStringLiteral("HSB");
    case ColorReadout::Cmyk:
        return QStringLiteral("CMYK");
    case ColorReadout::Lab:
        return QStringLiteral("Lab");
    case ColorReadout::TotalInk:
        return QStringLiteral("Total Ink");
    case ColorReadout::Opacity:
        return QStringLiteral("Opacity");
    }
    return QString();
}

void InfoPanel::rebuildTopRight()
{
    grid_->removeWidget(topRight_->widget);
    delete topRight_->widget;
    delete topRight_;
    if (rulerMode_) {
        topRight_ = addReadout(grid_, 0, 1, {QStringLiteral("A"), QStringLiteral("L"), QStringLiteral("D2")},
                               QStringLiteral("info.protractor"), QString(), MenuKind::None);
    } else {
        topRight_ = addReadout(grid_, 0, 1,
                               {QStringLiteral("C"), QStringLiteral("M"), QStringLiteral("Y"),
                                QStringLiteral("K")},
                               QStringLiteral("tool.eyedropper"), QStringLiteral("8-bit"),
                               MenuKind::Color);
        topRight_->colorMode = ColorReadout::Cmyk;
    }
}

void InfoPanel::setView(PictureView* view)
{
    view_ = view;
    refresh();
}

void InfoPanel::setRulerCoordinates(const QPointF& origin, int unit)
{
    rulerOrigin_ = origin;
    if (unit != rulerUnit_ && unit >= 0 && unit <= int(MeasureUnit::Percent)) {
        rulerUnit_ = unit;
        position_->unit = static_cast<MeasureUnit>(unit);
        size_->unit = position_->unit;
    }
    refresh(false);
}

void InfoPanel::setCursorPosition(const QPointF& imagePos)
{
    cursor_ = imagePos;
    // A pointer move refreshes only the cursor-dependent readouts; the document
    // size line and the sampler list wait for a document or selection change.
    refresh(false);
}

void InfoPanel::setRulerMode(bool on)
{
    if (rulerMode_ == on) {
        return;
    }
    rulerMode_ = on;
    rebuildTopRight();
    refresh();
}

void InfoPanel::setToolInfo(const QString& name, const QStringList& hints)
{
    toolName_ = name;
    toolHints_ = hints;
    refreshToolLabel();
}

void InfoPanel::refreshToolLabel()
{
    if (!toolLabel_) {
        return;
    }
    if (toolName_.isEmpty() && toolHints_.isEmpty()) {
        toolLabel_->clear();
        return;
    }
    QStringList lines;
    if (!toolName_.isEmpty()) {
        lines << toolName_;
    }
    for (const QString& hint : toolHints_) {
        lines << capitaliseFirst(hint);
    }
    toolLabel_->setText(lines.join(QLatin1Char('\n')));
}

void InfoPanel::refresh() { refresh(true); }

void InfoPanel::updatePanelMenu(QMenu* menu)
{
    if (!scaleLabel_) {
        return;
    }
    for (auto* options : menu->actions()) {
        if (options->text() != QStringLiteral("Panel Options…")) {
            continue;
        }
        if (!options->menu()) {
            auto* panelOptions = new QMenu(menu);
            options->setMenu(panelOptions);
            options->setEnabled(true);
            options->setToolTip(QString());
            auto* scale = panelOptions->addAction(tr("Measurement Scale"));
            scale->setCheckable(true);
            scale->setChecked(showScale_);
            connect(scale, &QAction::toggled, this, [this](bool visible) {
                showScale_ = visible;
                refresh();
            });
        } else if (!options->menu()->actions().isEmpty()) {
            options->menu()->actions().front()->setChecked(showScale_);
        }
        break;
    }
}

void InfoPanel::refresh(bool full)
{
    if (!view_ || !view_->has_document()) {
        setValues(topLeft_, {});
        setValues(topRight_, {});
        setValues(position_, {});
        setValues(size_, {});
        docLabel_->clear();
        docDetailsLabel_->clear();
        layerInfoLabel_->clear();
        layerPixelLabel_->clear();
        if (scaleLabel_) {
            scaleLabel_->clear();
            scaleLabel_->hide();
        }
        samplerCount_ = 0;
        for (auto* sampler : samplers_) sampler->widget->hide();
        return;
    }

    const int width = view_->document_width();
    const int height = view_->document_height();

    const int x = int(std::floor(cursor_.x()));
    const int y = int(std::floor(cursor_.y()));

    setValues(position_, {formatMeasure(x - rulerOrigin_.x(), position_->unit, width),
                          formatMeasure(y - rulerOrigin_.y(), position_->unit, height)});

    const bool inside = x >= 0 && y >= 0 && x < width && y < height;
    if (inside) {
        // The readout follows the pointer; a pending Move composite must not
        // stall it. It catches up on the next refresh after the worker lands.
        const auto wantsSceneColor = [](const Readout* readout) {
            const auto mode = readout->colorMode;
            return readout->bits == 32 && (mode == ColorReadout::ActualColor
                || mode == ColorReadout::Rgb || mode == ColorReadout::Grayscale);
        };
        const bool leftNative = wantsSceneColor(topLeft_);
        const bool rightNative = !rulerMode_ && wantsSceneColor(topRight_);
        const auto scene = leftNative || rightNative ? hdr_scene_pixel(*view_, x, y)
                                                     : ::rust::Vec<double>{};
        QColor legacy;
        const auto refreshReadout = [&](Readout* readout, bool native) {
            if (native && scene.size() == 4) {
                const auto format = [](double value) {
                    return uiNumericLocale().toString(value, 'g', 7);
                };
                if (readout->colorMode == ColorReadout::Grayscale) {
                    setValues(readout, {format(0.2126 * scene[0] + 0.7152 * scene[1] + 0.0722 * scene[2])});
                } else {
                    setValues(readout, {format(scene[0]), format(scene[1]), format(scene[2])});
                }
                return;
            }
            if (!legacy.isValid()) {
                legacy = QColor::fromRgba(QRgb(view_->composite_argb(x, y)));
            }
            refreshColorBlock(readout, legacy);
        };
        refreshReadout(topLeft_, leftNative);
        if (!rulerMode_) {
            refreshReadout(topRight_, rightNative);
        }
    } else {
        setValues(topLeft_, {});
        if (!rulerMode_) {
            setValues(topRight_, {});
        }
    }

    if (rulerMode_) {
        // [X, Y, W, H, A, D1]; empty when no measuring line exists.
        const ::rust::Vec<double> m = ruler_measurement(*view_);
        if (m.size() >= 6) {
            const auto locale = uiNumericLocale();
            setValues(topRight_, {locale.toString(m[4], 'f', 1) + QChar(u'°'),
                                  position_->unit == MeasureUnit::Pixels ? locale.toString(m[5], 'f', 1) : formatMeasure(m[5], position_->unit, width),
                                  m.size() == 7 ? (position_->unit == MeasureUnit::Pixels ? locale.toString(m[6], 'f', 1) : formatMeasure(m[6], position_->unit, width)) : QString()});
            setValues(size_, {formatMeasure(m[2], size_->unit, width),
                              formatMeasure(m[3], size_->unit, height)});
        } else {
            setValues(topRight_, {});
            setValues(size_, {});
        }
    } else {
        const selection_api::SelectionBounds bounds = selection_api::bounds(*view_);
        if (bounds.valid) {
            setValues(size_, {formatMeasure(double(bounds.width), size_->unit, width),
                              formatMeasure(double(bounds.height), size_->unit, height)});
        } else {
            setValues(size_, {});
        }
    }

    refreshLayerPixel(x, y, inside);

    if (full) {
        refreshDocumentRows(width, height);
    }
}

void InfoPanel::refreshLayerPixel(int x, int y, bool inside)
{
    if (!layerPixelLabel_) {
        return;
    }
    const QString path = view_ ? view_->active_layer_path() : QString();
    if (!inside || path.isEmpty()) {
        layerPixelLabel_->setText(tr("Layer pixel: —"));
        return;
    }
    const ::rust::Vec<int32_t> rgba = layer_pixel_at(*view_, path, x, y);
    if (rgba.size() != 4) {
        layerPixelLabel_->setText(tr("Layer pixel: —"));
        return;
    }
    const auto locale = uiNumericLocale();
    layerPixelLabel_->setText(
        tr("Layer pixel: R : %1  G : %2  B : %3  A : %4")
            .arg(locale.toString(rgba[0]), locale.toString(rgba[1]),
                 locale.toString(rgba[2]), locale.toString(rgba[3])));
}

void InfoPanel::refreshDocumentRows(int width, int height)
{
    if (scaleLabel_) {
        const auto scale = measurement_scale_values(*view_);
        const auto locale = uiNumericLocale();
        const QString pixels = locale.toString(scale.size() == 2 ? int(scale[0]) : 1);
        const QString logical =
            locale.toString(scale.size() == 2 ? scale[1] : 1.0, 'g', QLocale::FloatingPointShortest);
        scaleLabel_->setText(tr("%1 px = %2 %3").arg(pixels, logical, measurement_scale_units(*view_)));
        scaleLabel_->setVisible(showScale_);
    }
    docLabel_->setText(documentSizesText(view_));

    const auto locale = uiNumericLocale();
    const QString mode = QString(channels_mode(*view_));
    QStringList channelNames = colourChannelNames(mode);
    channelNames += channels_alpha_names(*view_);
    const QVector<layers_api::LayerRow> rows = layers_api::rows(*view_);
    int layerCount = 0;
    int groupCount = 0;
    for (const auto& row : rows) {
        if (row.kind == QLatin1String("group")) {
            ++groupCount;
        } else {
            ++layerCount;
        }
    }
    const ::rust::Vec<double> bytes = document_size_bytes(*view_);
    const double diskBytes = bytes.size() == 2 ? bytes[1] : 0.0;
    const QString path = view_->file_path();
    const QString groups =
        groupCount == 0 ? QString()
                        : (groupCount == 1 ? tr(" (1 group)")
                                           : tr(" (%1 groups)").arg(locale.toString(groupCount)));
    const QStringList docLines = {
        tr("Size: %1 × %2 px · %3 × %4 in · %5 × %6 cm")
            .arg(locale.toString(width), locale.toString(height),
                 formatMeasure(double(width), MeasureUnit::Inches, width),
                 formatMeasure(double(height), MeasureUnit::Inches, height),
                 formatMeasure(double(width), MeasureUnit::Centimeters, width),
                 formatMeasure(double(height), MeasureUnit::Centimeters, height)),
        tr("Color: %1 · %2-bit/channel · Channels (%3): %4")
            .arg(colourModeText(mode), locale.toString(view_->document_depth_bits()),
                 locale.toString(int(channelNames.size())),
                 channelNames.isEmpty() ? QStringLiteral("—")
                                        : channelNames.join(QStringLiteral(", "))),
        tr("Layers: %1%2 · File: %3 · Modified: %4")
            .arg(locale.toString(layerCount), groups, fileSizeText(diskBytes),
                 view_->is_dirty() ? tr("Yes") : tr("No")),
        tr("Path: %1").arg(path.isEmpty() ? tr("Untitled") : path),
    };
    docDetailsLabel_->setText(docLines.join(QLatin1Char('\n')));

    const QString activePath = view_->active_layer_path();
    const layers_api::LayerRow* activeRow = nullptr;
    for (const auto& row : rows) {
        if (row.path == activePath) {
            activeRow = &row;
            break;
        }
    }
    if (activePath.isEmpty() || !activeRow) {
        layerInfoLabel_->setText(tr("Layer: None"));
    } else {
        QString line = tr("Layer: %1 (%2)").arg(activeRow->name, layerTypeText(*activeRow));
        const transform_api::LayerRect rect = transform_api::layerRect(*view_, activePath);
        if (rect.valid && activeRow->kind != QLatin1String("group")) {
            line += tr(" · %1 × %2 px")
                        .arg(locale.toString(rect.width()), locale.toString(rect.height()));
        }
        const QStringList channels = layer_channel_names(*view_, activePath);
        layerInfoLabel_->setText(
            line + QLatin1Char('\n')
            + tr("Layer channels: %1")
                  .arg(channels.isEmpty() ? QStringLiteral("—")
                                          : channels.join(QStringLiteral(", "))));
    }

    refreshSamplers();
}

void InfoPanel::refreshSamplers()
{
    samplerCount_ = view_ && view_->has_document() ? qMin(4, marker_count(*view_, 0)) : 0;
    for (int i = 0; i < 4; ++i) {
        Readout* r = samplers_[i];
        r->widget->setVisible(i < samplerCount_);
        if (i >= samplerCount_) continue;
        const auto pos = marker_at(*view_, 0, i);
        if (pos.size() != 2) { r->position->clear(); setValues(r, {}); continue; }
        const int x = pos[0], y = pos[1];
        const auto locale = uiNumericLocale();
        r->position->setText(QStringLiteral("#%1  %2, %3")
                                 .arg(locale.toString(i + 1), locale.toString(x), locale.toString(y)));
        if (x < 0 || y < 0 || x >= view_->document_width() || y >= view_->document_height()) {
            setValues(r, {}); continue;
        }
        const bool native = r->bits == 32 && (r->colorMode == ColorReadout::ActualColor
            || r->colorMode == ColorReadout::Rgb || r->colorMode == ColorReadout::Grayscale);
        const auto scene = native ? hdr_scene_pixel(*view_, x, y) : ::rust::Vec<double>{};
        const bool nativeScene = native && scene.size() == 4;
        if (r->bits == 8) {
            r->footer->setText(tr("8-bit"));
        } else if (nativeScene) {
            r->footer->setText(tr("32-bit scene"));
        } else {
            r->footer->setText(tr("%1-bit scaled").arg(r->bits));
        }
        r->footer->setToolTip(r->bits != 8 && !nativeScene
                                  ? tr("Scaled from an 8-bit composite sample") : QString());
        if (nativeScene) {
            const auto format = [](double v) { return uiNumericLocale().toString(v, 'g', 7); };
            if (r->colorMode == ColorReadout::Grayscale)
                setValues(r, {format(0.2126 * scene[0] + 0.7152 * scene[1] + 0.0722 * scene[2])});
            else setValues(r, {format(scene[0]), format(scene[1]), format(scene[2])});
        } else {
            refreshColorBlock(r, QColor::fromRgba(QRgb(view_->composite_argb(x, y))));
        }
    }
    layoutSamplers();
}

void InfoPanel::layoutSamplers()
{
    int minimum = 0;
    for (int i = 0; i < samplerCount_; ++i) minimum = qMax(minimum, samplers_[i]->widget->sizeHint().width());
    const int available = contentWidget_ && contentWidget_->width() > 0
                              ? contentWidget_->width()
                              : contentsRect().width();
    const int columns = available >= 2 * minimum + 8 ? 2 : 1;
    if (columns == samplerColumns_) return;
    samplerColumns_ = columns;
    for (int i = 0; i < 4; ++i) {
        samplerGrid_->removeWidget(samplers_[i]->widget);
        samplerGrid_->addWidget(samplers_[i]->widget, i / samplerColumns_, i % samplerColumns_);
    }
    samplerGrid_->setColumnStretch(0, 1);
    samplerGrid_->setColumnStretch(1, samplerColumns_ == 2 ? 1 : 0);
}

void InfoPanel::resizeEvent(QResizeEvent* event)
{
    QWidget::resizeEvent(event);
    layoutSamplers();
}

int InfoPanel::samplerCountForTest() const { return samplerCount_; }
int InfoPanel::samplerColumnsForTest() const { return samplerColumns_; }
bool InfoPanel::samplerCellFitsForTest(int i) const
{
    return i >= 0 && i < samplerCount_ && samplers_[i]->widget->width() >= samplers_[i]->widget->minimumSizeHint().width();
}
QString InfoPanel::samplerCellTextForTest(int i) const
{
    return i >= 0 && i < samplerCount_ ? samplers_[i]->position->text() + QStringLiteral("  ") + blockText(samplers_[i]) : QString();
}
QString InfoPanel::samplerFooterForTest(int i) const
{
    return i >= 0 && i < samplerCount_ ? samplers_[i]->footer->text() : QString();
}
QStringList InfoPanel::samplerMenuForTest(int i) const
{
    QStringList result;
    if (i >= 0 && i < 4) for (QAction* a : samplers_[i]->button->menu()->actions()) if (!a->isSeparator()) result << a->text();
    return result;
}
void InfoPanel::setSamplerModeForTest(int i, const QString& mode)
{
    if (i >= 0 && i < 4) for (QAction* a : samplers_[i]->button->menu()->actions()) if (a->text() == mode) { a->trigger(); break; }
}
void InfoPanel::setSamplerDepthForTest(int i, int bits)
{
    if (i >= 0 && i < 4) setBitDepth(samplers_[i], bits);
}
QString InfoPanel::samplerTextForTest() const
{
    QStringList text;
    for (int i = 0; i < samplerCount_; ++i) text << samplerCellTextForTest(i);
    return text.join(QLatin1Char('\n'));
}

QString InfoPanel::colorBlockTextForTest(int index) const
{
    return blockText(index == 1 ? topRight_ : topLeft_);
}

QString InfoPanel::colorFooterForTest(int index) const
{
    const Readout* readout = index == 1 ? topRight_ : topLeft_;
    return readout->footer ? readout->footer->text() : QString();
}

QString InfoPanel::colorModeForTest(int index) const
{
    return colorModeName((index == 1 ? topRight_ : topLeft_)->colorMode);
}

bool InfoPanel::sizeBlockHasMenuForTest() const { return size_->button->menu() != nullptr; }

QString InfoPanel::positionTextForTest() const
{
    QStringList values;
    for (const QLabel* label : position_->values) {
        values << label->text();
    }
    return values.join(QString()).isEmpty() ? QString() : values.join(QStringLiteral(", "));
}

QString InfoPanel::sizeTextForTest() const
{
    QStringList values;
    for (const QLabel* label : size_->values) {
        values << label->text();
    }
    return values.join(QString()).isEmpty() ? QString() : values.join(QStringLiteral(" × "));
}

QString InfoPanel::rulerTextForTest() const
{
    QStringList values;
    for (const QLabel* label : topRight_->values) {
        values << label->text();
    }
    while (!values.isEmpty() && values.last().isEmpty()) values.removeLast();
    return values.join(QStringLiteral("  "));
}

QString InfoPanel::docTextForTest() const { return docLabel_->text(); }

QString InfoPanel::documentDetailsForTest() const
{
    return docDetailsLabel_ ? docDetailsLabel_->text() : QString();
}

QString InfoPanel::layerDetailsForTest() const
{
    return layerInfoLabel_ ? layerInfoLabel_->text() : QString();
}

QString InfoPanel::layerPixelForTest() const
{
    return layerPixelLabel_ ? layerPixelLabel_->text() : QString();
}

QString InfoPanel::toolTextForTest() const
{
    return toolLabel_ ? toolLabel_->text() : QString();
}

void InfoPanel::setColorModeForTest(int index, const QString& mode)
{
    Readout* readout = index == 1 ? topRight_ : topLeft_;
    if (mode.compare(QStringLiteral("Actual Color"), Qt::CaseInsensitive) == 0) {
        applyColorMode(readout, ColorReadout::ActualColor);
    } else if (mode.compare(QStringLiteral("Proof Color"), Qt::CaseInsensitive) == 0) {
        applyColorMode(readout, ColorReadout::ProofColor);
    } else if (mode.compare(QStringLiteral("Grayscale"), Qt::CaseInsensitive) == 0) {
        applyColorMode(readout, ColorReadout::Grayscale);
    } else if (mode.compare(QStringLiteral("RGB"), Qt::CaseInsensitive) == 0) {
        applyColorMode(readout, ColorReadout::Rgb);
    } else if (mode.compare(QStringLiteral("HSB"), Qt::CaseInsensitive) == 0) {
        applyColorMode(readout, ColorReadout::Hsb);
    } else if (mode.compare(QStringLiteral("CMYK"), Qt::CaseInsensitive) == 0) {
        applyColorMode(readout, ColorReadout::Cmyk);
    } else if (mode.compare(QStringLiteral("Lab"), Qt::CaseInsensitive) == 0) {
        applyColorMode(readout, ColorReadout::Lab);
    } else if (mode.compare(QStringLiteral("Total Ink"), Qt::CaseInsensitive) == 0) {
        applyColorMode(readout, ColorReadout::TotalInk);
    } else if (mode.compare(QStringLiteral("Opacity"), Qt::CaseInsensitive) == 0) {
        applyColorMode(readout, ColorReadout::Opacity);
    }
}

void InfoPanel::setBitDepthForTest(int index, int bits)
{
    setBitDepth(index == 1 ? topRight_ : topLeft_, bits);
}

QStringList InfoPanel::colorMenuTextsForTest(int index) const
{
    const Readout* readout = index == 1 ? topRight_ : topLeft_;
    QStringList texts;
    if (readout && readout->button && readout->button->menu()) {
        for (QAction* action : readout->button->menu()->actions()) {
            texts << (action->isSeparator() ? QStringLiteral("---") : action->text());
        }
    }
    return texts;
}

void InfoPanel::setMeasurementUnitForTest(int index, const QString& unit)
{
    Readout* readout = index == 1 ? size_ : position_;
    if (unit.compare(QStringLiteral("Pixels"), Qt::CaseInsensitive) == 0) {
        applyUnit(readout, MeasureUnit::Pixels);
    } else if (unit.compare(QStringLiteral("Inches"), Qt::CaseInsensitive) == 0) {
        applyUnit(readout, MeasureUnit::Inches);
    } else if (unit.compare(QStringLiteral("Centimeters"), Qt::CaseInsensitive) == 0) {
        applyUnit(readout, MeasureUnit::Centimeters);
    } else if (unit.compare(QStringLiteral("Millimeters"), Qt::CaseInsensitive) == 0) {
        applyUnit(readout, MeasureUnit::Millimeters);
    } else if (unit.compare(QStringLiteral("Points"), Qt::CaseInsensitive) == 0) {
        applyUnit(readout, MeasureUnit::Points);
    } else if (unit.compare(QStringLiteral("Picas"), Qt::CaseInsensitive) == 0) {
        applyUnit(readout, MeasureUnit::Picas);
    } else if (unit.compare(QStringLiteral("Percent"), Qt::CaseInsensitive) == 0) {
        applyUnit(readout, MeasureUnit::Percent);
    }
}

} // namespace pictura

#include "moc_info_panel.cpp"
