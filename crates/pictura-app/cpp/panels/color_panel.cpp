#include "color_panel.h"

#include "color_picker_dialog.h"
#include "color_picker_math.h"
#include "panels/color_swatch_widget.h"

#include <QtCore/QEvent>
#include <QtCore/QRegularExpression>
#include <QtCore/QSignalBlocker>
#include <QtGui/QMouseEvent>
#include <QtGui/QRegularExpressionValidator>
#include <QtWidgets/QHBoxLayout>
#include <QtWidgets/QLabel>
#include <QtWidgets/QLineEdit>
#include <QtWidgets/QPushButton>
#include <QtWidgets/QSizePolicy>
#include <QtWidgets/QSpinBox>
#include <QtWidgets/QVBoxLayout>

namespace pictura {

ColorState::ColorState(QObject* parent)
    : QObject(parent)
{
}

void ColorState::setForeground(const QColor& color)
{
    if (!color.isValid() || (color == foreground_ && !hdrForeground_)) {
        return;
    }
    hdrForeground_.reset();
    foreground_ = color;
    emit foregroundChanged(foreground_);
}

void ColorState::setBackground(const QColor& color)
{
    if (!color.isValid() || (color == background_ && !hdrBackground_)) {
        return;
    }
    hdrBackground_.reset();
    background_ = color;
    emit backgroundChanged(background_);
}

void ColorState::setForegroundActive(bool foreground)
{
    if (foregroundActive_ == foreground) {
        return;
    }
    foregroundActive_ = foreground;
    emit activeChanged(foregroundActive_);
}

void ColorState::setMaskActive(bool mask)
{
    maskActive_ = mask;
}

ColorPanel::ColorPanel(ColorState* state, QWidget* parent)
    : QWidget(parent)
    , state_(state)
{
    auto* layout = new QVBoxLayout(this);
    layout->setContentsMargins(4, 4, 4, 4);
    layout->setSpacing(6);

    // Foreground/background swatches: a click selects the active colour; a
    // double-click opens the picker for that swatch.
    auto* swatchRow = new QHBoxLayout();
    fgSwatch_ = new ColorSwatchWidget(this);
    bgSwatch_ = new ColorSwatchWidget(this);
    fgSwatch_->setFixedSize(44, 26);
    bgSwatch_->setFixedSize(44, 26);
    fgSwatch_->setFlat(true);
    bgSwatch_->setFlat(true);
    fgSwatch_->setObjectName(QStringLiteral("colorPanelForeground"));
    bgSwatch_->setObjectName(QStringLiteral("colorPanelBackground"));
    fgSwatch_->setToolTip(tr("Foreground color"));
    bgSwatch_->setToolTip(tr("Background color"));
    fgSwatch_->installEventFilter(this);
    bgSwatch_->installEventFilter(this);
    swatchRow->addWidget(fgSwatch_);
    swatchRow->addWidget(bgSwatch_);
    swatchRow->addStretch(1);
    layout->addLayout(swatchRow);

    // Photoshop's Color panel: the colour field with the hue ramp beside it.
    auto* pickerRow = new QHBoxLayout();
    pickerRow->setSpacing(6);
    plane_ = new ColorPlane(this);
    // Keep the docked panel's minimum compact with the extra fields row.
    plane_->setMinimumHeight(88);
    ramp_ = new ColorRamp(this);
    pickerRow->addWidget(plane_, 1);
    pickerRow->addWidget(ramp_);
    layout->addLayout(pickerRow, 1);

    auto* fieldsFooter = new QWidget(this);
    fieldsFooter->setObjectName(QStringLiteral("colorPanelFields"));
    auto* fieldsRow = new QHBoxLayout(fieldsFooter);
    fieldsRow->setContentsMargins(0, 0, 0, 0);
    fieldsRow->setSpacing(4);
    auto* hashLabel = new QLabel(QStringLiteral("#"), fieldsFooter);
    hex_ = new QLineEdit(fieldsFooter);
    hex_->setObjectName(QStringLiteral("colorPanelHex"));
    hex_->setMaxLength(8);
    hex_->setValidator(new QRegularExpressionValidator(
        QRegularExpression(QStringLiteral("(?:#|0[xX])?[0-9A-Fa-f]{0,6}")), this));
    hex_->setMinimumWidth(48);
    hex_->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Fixed);
    hex_->setToolTip(tr("Hexadecimal color"));
    hex_->setAccessibleName(tr("Hex color"));
    hashLabel->setBuddy(hex_);
    fieldsRow->addWidget(hashLabel);
    fieldsRow->addWidget(hex_, 3);

    const auto addChannel = [&](const QString& label, const QString& name, QSpinBox** out) {
        auto* channelLabel = new QLabel(label, fieldsFooter);
        auto* box = new QSpinBox(fieldsFooter);
        box->setObjectName(name);
        box->setRange(0, 255);
        box->setButtonSymbols(QAbstractSpinBox::NoButtons);
        box->setMinimumWidth(36);
        box->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Fixed);
        box->setAccessibleName(label);
        channelLabel->setBuddy(box);
        fieldsRow->addWidget(channelLabel);
        fieldsRow->addWidget(box, 2);
        *out = box;
    };
    addChannel(tr("R"), QStringLiteral("colorPanelRed"), &red_);
    addChannel(tr("G"), QStringLiteral("colorPanelGreen"), &green_);
    addChannel(tr("B"), QStringLiteral("colorPanelBlue"), &blue_);
    layout->addWidget(fieldsFooter);
    compactHeight_ = fieldsRow->sizeHint().height() + layout->spacing();

    const auto pick = [this](int h, int s, int v) {
        selectColor(QColor::fromHsv(h, s, v));
    };
    connect(plane_, &ColorPlane::picked, this, pick);
    connect(ramp_, &ColorRamp::picked, this, pick);
    linkColorSliders(plane_, ramp_);
    connect(red_, &QSpinBox::valueChanged, this, [this](int) { onRgbEdited(); });
    connect(green_, &QSpinBox::valueChanged, this, [this](int) { onRgbEdited(); });
    connect(blue_, &QSpinBox::valueChanged, this, [this](int) { onRgbEdited(); });
    connect(hex_, &QLineEdit::textEdited, this, [this](const QString&) { onHexEdited(); });
    connect(hex_, &QLineEdit::editingFinished, this, &ColorPanel::onHexCommitted);

    connect(fgSwatch_, &QPushButton::clicked, this, [this] {
        if (state_) {
            state_->setForegroundActive(true);
        }
        syncControls();
    });
    connect(bgSwatch_, &QPushButton::clicked, this, [this] {
        if (state_) {
            state_->setForegroundActive(false);
        }
        syncControls();
    });
    if (state_) {
        connect(state_, &ColorState::foregroundChanged, this,
                [this](const QColor&) { syncControls(); });
        connect(state_, &ColorState::backgroundChanged, this,
                [this](const QColor&) { syncControls(); });
        connect(state_, &ColorState::activeChanged, this, [this](bool) { syncControls(); });
    }

    syncControls();
}

QSize ColorPanel::sizeHint() const
{
    QSize size = QWidget::sizeHint();
    size.setHeight(qMax(0, size.height() - compactHeight_));
    return size;
}

bool ColorPanel::eventFilter(QObject* watched, QEvent* event)
{
    if (event->type() == QEvent::MouseButtonDblClick
        && (watched == fgSwatch_ || watched == bgSwatch_)) {
        auto* mouse = static_cast<QMouseEvent*>(event);
        if (mouse->button() == Qt::LeftButton) {
            openSwatchPicker(watched == fgSwatch_);
            return true;
        }
    }
    return QWidget::eventFilter(watched, event);
}

void ColorPanel::openSwatchPicker(bool foreground)
{
    if (!state_) {
        return;
    }
    state_->setForegroundActive(foreground);
    state_->openColorPicker(foreground, this,
                            foreground ? tr("Foreground Color") : tr("Background Color"));
    syncControls();
}

void ColorPanel::selectColor(const QColor& color)
{
    if (!state_ || !color.isValid()) {
        return;
    }
    if (state_->foregroundActive()) {
        state_->setForeground(color);
    } else {
        state_->setBackground(color);
    }
}

QColor ColorPanel::activeColor() const
{
    if (!state_) {
        return QColor();
    }
    return state_->foregroundActive() ? state_->foreground() : state_->background();
}

void ColorPanel::syncControls()
{
    if (!state_) {
        return;
    }
    const QColor color = activeColor();
    int h = 0;
    int s = 0;
    int v = 0;
    color.getHsv(&h, &s, &v);
    plane_->setHsv(h, s, v);
    ramp_->setHsv(h, s, v);
    paintSwatch(fgSwatch_, state_->foreground(), state_->foregroundActive());
    paintSwatch(bgSwatch_, state_->background(), !state_->foregroundActive());
    const QSignalBlocker blockHex(hex_);
    const QSignalBlocker blockRed(red_);
    const QSignalBlocker blockGreen(green_);
    const QSignalBlocker blockBlue(blue_);
    hex_->setText(color.name().mid(1).toUpper());
    red_->setValue(color.red());
    green_->setValue(color.green());
    blue_->setValue(color.blue());
}

void ColorPanel::paintSwatch(ColorSwatchWidget* button, const QColor& color, bool active)
{
    button->setColor(color);
    button->setActive(active);
}

void ColorPanel::onRgbEdited()
{
    if (!state_) {
        return;
    }
    selectColor(QColor(red_->value(), green_->value(), blue_->value()));
}

void ColorPanel::onHexEdited()
{
    if (hexDigits(hex_->text()).size() == 6) {
        applyHex(hex_->text());
    }
}

void ColorPanel::onHexCommitted()
{
    if (applyHex(hex_->text())) {
        return;
    }
    const QString canonical = activeColor().name().mid(1).toUpper();
    if (hex_->text() != canonical) {
        const QSignalBlocker block(hex_);
        hex_->setText(canonical);
    }
}

bool ColorPanel::applyHex(const QString& text)
{
    QColor color;
    if (!parseHexColor(text, &color)) {
        return false;
    }
    const int cursor = hex_->cursorPosition();
    selectColor(color);
    const QString canonical = color.name().mid(1).toUpper();
    const QSignalBlocker block(hex_);
    if (hex_->text() != canonical) {
        hex_->setText(canonical);
    }
    hex_->setCursorPosition(qBound(0, cursor, hex_->text().size()));
    return true;
}

} // namespace pictura

#include "moc_color_panel.cpp"
