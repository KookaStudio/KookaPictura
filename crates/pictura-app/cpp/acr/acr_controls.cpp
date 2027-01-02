#include "acr_controls.h"

#include "acr_settings.h"
#include "theme.h"

#include <QtCore/QtGlobal>
#include <QtCore/QSignalBlocker>
#include <QtGui/QLinearGradient>
#include <QtGui/QMouseEvent>
#include <QtGui/QPainter>
#include <QtGui/QPainterPath>
#include <QtGui/QPolygonF>
#include <QtGui/QResizeEvent>
#include <QtWidgets/QAbstractSpinBox>
#include <QtWidgets/QCheckBox>
#include <QtWidgets/QComboBox>
#include <QtWidgets/QFrame>
#include <QtWidgets/QHBoxLayout>
#include <QtWidgets/QLabel>
#include <QtWidgets/QLineEdit>
#include <QtWidgets/QVBoxLayout>

#include <cmath>

namespace pictura {

namespace {

constexpr int kRowHeight = 20;
constexpr int kHandleHalf = 6;
constexpr int kFieldWidth = 54;
constexpr int kTrackTop = kRowHeight + 4;
constexpr int kTrackHeight = 6;
constexpr int kDashWidth = 3;

class ClickSelector : public QObject {
public:
    using QObject::QObject;

protected:
    bool eventFilter(QObject* watched, QEvent* event) override
    {
        if (event->type() == QEvent::MouseButtonRelease
            && static_cast<QMouseEvent*>(event)->button() == Qt::LeftButton) {
            auto* edit = static_cast<QLineEdit*>(watched);
            if (!edit->hasSelectedText()) {
                edit->selectAll();
            }
        }
        return false;
    }
};

// The pointer: a small house — a roof over a square body — centred on the
// handle x with its tip at the top of the track. The half pixel keeps the
// outline inside the track's first row.
QPolygonF housePolygon(int cx)
{
    const double tip = kTrackTop + 0.5;
    QPolygonF house;
    house << QPointF(cx, tip) << QPointF(cx + kHandleHalf, tip + 6.0)
          << QPointF(cx + kHandleHalf, tip + 11.0) << QPointF(cx - kHandleHalf, tip + 11.0)
          << QPointF(cx - kHandleHalf, tip + 6.0);
    return house;
}

void drawHouse(QPainter& painter, int cx, const QWidget& slider, bool active)
{
    painter.setPen(Theme::tokenColor(QStringLiteral("border")));
    const QColor accent = slider.palette().color(QPalette::Highlight);
    if (!slider.isEnabled()) {
        painter.setBrush(Theme::panelColor());
    } else if (active) {
        painter.setBrush(accent);
    } else {
        if (slider.underMouse()) {
            painter.setPen(accent);
        }
        painter.setBrush(Theme::tokenColor(QStringLiteral("content-control")));
    }
    painter.drawPolygon(housePolygon(cx));
}

QList<QColor> effectiveRamp(const QList<QColor>& ramp)
{
    if (ramp.size() >= 2) {
        return ramp;
    }
    return {Theme::panelColor().darker(135), Theme::panelColor().lighter(118)};
}

void fillGroove(QPainter& painter, const QRect& groove, const QList<QColor>& ramp)
{
    const QList<QColor> stops = effectiveRamp(ramp);
    QLinearGradient gradient(groove.topLeft(), groove.topRight());
    for (int i = 0; i < stops.size(); ++i) {
        gradient.setColorAt(double(i) / double(stops.size() - 1), stops.at(i));
    }
    painter.fillRect(groove, gradient);
}

void fillDashedEnd(QPainter& painter, const QRect& groove)
{
    const int start = groove.left();
    const int span = groove.width();
    const int count = qMax(1, (span + kDashWidth - 1) / kDashWidth);
    for (int i = 0; i < count; ++i) {
        QColor dash = i % 2 == 0 ? Qt::black : Qt::white;
        dash.setAlphaF(float(i + 1) / float(count));
        painter.fillRect(start + i * kDashWidth, groove.top(), kDashWidth, groove.height(), dash);
    }
}

// The outline runs through pixel centres, so it covers exactly one pixel.
void drawGrooveOutline(QPainter& painter, const QRect& groove)
{
    painter.setPen(QColor(0, 0, 0, 130));
    painter.setBrush(Qt::NoBrush);
    painter.drawRoundedRect(QRectF(groove).adjusted(0.5, 0.5, -0.5, -0.5), 2.5, 2.5);
}

} // namespace

void acrSelectValueOnClick(QLineEdit* edit)
{
    edit->installEventFilter(new ClickSelector(edit));
}

AcrValueField::AcrValueField(QWidget* parent)
    : QDoubleSpinBox(parent)
{
    acrSelectValueOnClick(lineEdit());
}

QString AcrValueField::textFromValue(double value) const
{
    const QString text = QDoubleSpinBox::textFromValue(value);
    return value > 0.0 && minimum() < 0.0 ? QLatin1Char('+') + text : text;
}

AcrSlider::AcrSlider(const QString& label, double minimum, double maximum, double value,
                     int decimals, QWidget* parent)
    : QWidget(parent), min_(minimum), max_(maximum), value_(qBound(minimum, value, maximum)),
      decimals_(decimals)
{
    setSizePolicy(QSizePolicy::Preferred, QSizePolicy::Fixed);
    setAttribute(Qt::WA_Hover);
    label_ = new QLabel(label, this);
    label_->setCursor(Qt::SizeHorCursor);
    label_->installEventFilter(this);
    field_ = new AcrValueField(this);
    field_->setAccessibleName(label);
    field_->setDecimals(decimals);
    field_->setRange(minimum, maximum);
    field_->setSingleStep(decimals > 0 ? 0.05 : 1.0);
    field_->setValue(value_);
    field_->setButtonSymbols(QAbstractSpinBox::NoButtons);
    field_->setFrame(false);
    field_->setAlignment(Qt::AlignRight | Qt::AlignVCenter);
    connect(field_, QOverload<double>::of(&QDoubleSpinBox::valueChanged), this, [this](double v) {
        if (updating_ || qFuzzyCompare(v + 1.0, value_ + 1.0)) {
            return;
        }
        value_ = v;
        update();
        emit valueChanged();
    });
}

double AcrSlider::value() const
{
    return value_;
}

void AcrSlider::setValue(double value)
{
    value_ = qBound(min_, value, max_);
    updating_ = true;
    field_->setValue(value_);
    updating_ = false;
    update();
}

void AcrSlider::setRamp(const QList<QColor>& stops)
{
    ramp_ = stops;
    update();
}

void AcrSlider::setDashedEnd(bool dashed)
{
    dashedEnd_ = dashed;
    update();
}

void AcrSlider::setValueFill(bool fill)
{
    valueFill_ = fill;
    update();
}

double AcrSlider::originFraction() const
{
    if (min_ < 0.0 && max_ > 0.0) {
        return (0.0 - min_) / (max_ - min_);
    }
    return 0.0;
}

void AcrSlider::setRange(double minimum, double maximum)
{
    const QSignalBlocker block(field_);
    min_ = minimum;
    max_ = maximum;
    field_->setRange(minimum, maximum);
    setValue(value_);
}

void AcrSlider::setReciprocalScale(bool reciprocal)
{
    reciprocal_ = reciprocal && min_ > 0.0;
    update();
}

double AcrSlider::fractionForValue(double value) const
{
    if (max_ <= min_) {
        return 0.0;
    }
    if (reciprocal_) {
        return (1.0 / min_ - 1.0 / value) / (1.0 / min_ - 1.0 / max_);
    }
    return (value - min_) / (max_ - min_);
}

double AcrSlider::valueForFraction(double t) const
{
    if (reciprocal_ && max_ > min_) {
        return 1.0 / (1.0 / min_ - t * (1.0 / min_ - 1.0 / max_));
    }
    return min_ + t * (max_ - min_);
}

int AcrSlider::xForValue(double value) const
{
    const int span = qMax(1, width() - 2 * kHandleHalf);
    return kHandleHalf + qRound(fractionForValue(value) * span);
}

double AcrSlider::valueForX(int x) const
{
    const int span = qMax(1, width() - 2 * kHandleHalf);
    const double t = qBound(0.0, double(x - kHandleHalf) / double(span), 1.0);
    const double raw = valueForFraction(t);
    const double step = std::pow(10.0, -decimals_);
    return qBound(min_, qRound(raw / step) * step, max_);
}

void AcrSlider::setFromX(int x)
{
    const double next = valueForX(x);
    if (qFuzzyCompare(next + 1.0, value_ + 1.0)) {
        return;
    }
    setValue(next);
    emit valueChanged();
}

void AcrSlider::activateField()
{
    field_->setFocus(Qt::MouseFocusReason);
    field_->selectAll();
}

void AcrSlider::resizeEvent(QResizeEvent* event)
{
    QWidget::resizeEvent(event);
    label_->setGeometry(0, 0, qMax(0, width() - kFieldWidth), kRowHeight);
    field_->setGeometry(width() - kFieldWidth, 0, kFieldWidth, kRowHeight);
}

QSize AcrSlider::sizeHint() const
{
    return QSize(200, kRowHeight + 20);
}

void AcrSlider::paintEvent(QPaintEvent*)
{
    QPainter painter(this);
    painter.setRenderHint(QPainter::Antialiasing, true);
    if (!isEnabled()) {
        painter.setOpacity(0.5);
    }
    const QRect groove(kHandleHalf, kTrackTop, qMax(1, width() - 2 * kHandleHalf), kTrackHeight);

    QPainterPath clip;
    clip.addRoundedRect(groove, 3, 3);
    painter.save();
    painter.setClipPath(clip);
    fillGroove(painter, groove, ramp_);
    if (dashedEnd_) {
        fillDashedEnd(painter, groove);
    }
    const int handleX = xForValue(value_);
    if (valueFill_) {
        const int originX = kHandleHalf + qRound(originFraction() * groove.width());
        QColor fill = palette().color(QPalette::Highlight);
        fill.setAlpha(90);
        painter.fillRect(QRect(qMin(originX, handleX), groove.top(), qAbs(handleX - originX),
                               groove.height()),
                         fill);
    }
    painter.restore();

    drawGrooveOutline(painter, groove);
    drawHouse(painter, handleX, *this, dragging_ || scrubbing_);
}

void AcrSlider::mousePressEvent(QMouseEvent* event)
{
    if (event->button() == Qt::LeftButton) {
        dragging_ = true;
        update();
        setFromX(event->position().toPoint().x());
        activateField();
        event->accept();
        return;
    }
    QWidget::mousePressEvent(event);
}

void AcrSlider::mouseMoveEvent(QMouseEvent* event)
{
    if (dragging_) {
        setFromX(event->position().toPoint().x());
        activateField();
        event->accept();
        return;
    }
    QWidget::mouseMoveEvent(event);
}

void AcrSlider::mouseReleaseEvent(QMouseEvent* event)
{
    if (event->button() == Qt::LeftButton && dragging_) {
        dragging_ = false;
        update();
        event->accept();
        return;
    }
    QWidget::mouseReleaseEvent(event);
}

bool AcrSlider::eventFilter(QObject* watched, QEvent* event)
{
    if (watched != label_) {
        return QWidget::eventFilter(watched, event);
    }
    if (event->type() == QEvent::MouseButtonPress) {
        auto* mouse = static_cast<QMouseEvent*>(event);
        if (mouse->button() == Qt::LeftButton) {
            scrubbing_ = true;
            update();
            scrubStartX_ = mouse->globalPosition().toPoint().x();
            scrubStartValue_ = value_;
            return true;
        }
    } else if (event->type() == QEvent::MouseMove && scrubbing_) {
        auto* mouse = static_cast<QMouseEvent*>(event);
        const int dx = mouse->globalPosition().toPoint().x() - scrubStartX_;
        const double span = max_ - min_;
        const double scale = std::pow(10.0, decimals_);
        setValue(std::round((scrubStartValue_ + dx * span / 200.0) * scale) / scale);
        activateField();
        emit valueChanged();
        return true;
    } else if (event->type() == QEvent::MouseButtonRelease) {
        scrubbing_ = false;
        update();
        return true;
    }
    return QWidget::eventFilter(watched, event);
}

AcrRangeSlider::AcrRangeSlider(const QString& label, double minimum, double maximum, double lo,
                               double hi, int decimals, QWidget* parent)
    : QWidget(parent), min_(minimum), max_(maximum), lo_(qBound(minimum, lo, maximum)),
      hi_(qBound(minimum, hi, maximum)), decimals_(decimals)
{
    setSizePolicy(QSizePolicy::Preferred, QSizePolicy::Fixed);
    setAttribute(Qt::WA_Hover);
    label_ = new QLabel(label, this);
    setFocusPolicy(Qt::StrongFocus);
    setAccessibleName(label);
    lowField_ = new AcrValueField(this);
    highField_ = new AcrValueField(this);
    slash_ = new QLabel(QStringLiteral("/"), this);
    slash_->setAlignment(Qt::AlignCenter);
    lowField_->setObjectName(QStringLiteral("acrLowerLimit"));
    highField_->setObjectName(QStringLiteral("acrUpperLimit"));
    for (auto* field : {lowField_, highField_}) {
        const bool lower = field == lowField_;
        field->setAccessibleName(lower ? tr("%1 lower limit").arg(label)
                                       : tr("%1 upper limit").arg(label));
        field->setButtonSymbols(QAbstractSpinBox::NoButtons);
        field->setFrame(false);
        field->setAlignment(Qt::AlignRight | Qt::AlignVCenter);
        field->setDecimals(decimals);
        field->setRange(minimum, maximum);
        field->setKeyboardTracking(false);
        connect(field, &QDoubleSpinBox::valueChanged, this, [this, lower](double value) {
            editLimit(lower,value);
            emit valueChanged();
        });
    }
    setValues(lo, hi);
}

double AcrRangeSlider::low() const
{
    return lo_;
}

double AcrRangeSlider::high() const
{
    return hi_;
}

void AcrRangeSlider::setValues(double lo, double hi)
{
    lo_ = qBound(min_, lo, max_);
    hi_ = qBound(lo_, hi, max_);
    const QSignalBlocker blockLow(lowField_);
    const QSignalBlocker blockHigh(highField_);
    lowField_->setValue(lo_);
    highField_->setValue(hi_);
    setAccessibleDescription(tr("%1 / %2. Use Shift for the upper limit.")
                                 .arg(lowField_->text(), highField_->text()));
    update();
}

void AcrRangeSlider::setRamp(const QList<QColor>& stops)
{
    ramp_ = stops;
    update();
}

int AcrRangeSlider::xForValue(double value) const
{
    const int span = qMax(1, width() - 2 * kHandleHalf);
    const double t = max_ > min_ ? (value - min_) / (max_ - min_) : 0.0;
    return kHandleHalf + qRound(t * span);
}

double AcrRangeSlider::valueForX(int x) const
{
    const int span = qMax(1, width() - 2 * kHandleHalf);
    const double t = qBound(0.0, double(x - kHandleHalf) / double(span), 1.0);
    const double step = std::pow(10.0, -decimals_);
    return qBound(min_, qRound((min_ + t * (max_ - min_)) / step) * step, max_);
}

void AcrRangeSlider::resizeEvent(QResizeEvent* event)
{
    QWidget::resizeEvent(event);
    constexpr int separator = 12;
    const int left = width() - 2 * kFieldWidth - separator;
    label_->setGeometry(0, 0, qMax(0, left), kRowHeight);
    lowField_->setGeometry(left, 0, kFieldWidth, kRowHeight);
    slash_->setGeometry(left + kFieldWidth, 0, separator, kRowHeight);
    highField_->setGeometry(width() - kFieldWidth, 0, kFieldWidth, kRowHeight);
}

QSize AcrRangeSlider::sizeHint() const
{
    return QSize(200, kRowHeight + 20);
}

void AcrRangeSlider::paintEvent(QPaintEvent*)
{
    QPainter painter(this);
    painter.setRenderHint(QPainter::Antialiasing, true);
    if (!isEnabled()) {
        painter.setOpacity(0.5);
    }
    const QRect groove(kHandleHalf, kTrackTop, qMax(1, width() - 2 * kHandleHalf), kTrackHeight);

    QPainterPath clip;
    clip.addRoundedRect(groove, 3, 3);
    painter.save();
    painter.setClipPath(clip);
    fillGroove(painter, groove, ramp_);
    painter.restore();

    drawGrooveOutline(painter, groove);
    const int low = xForValue(lo_);
    const int high = xForValue(hi_);
    painter.fillRect(low, groove.bottom() + 2, high - low, 2, palette().color(QPalette::Highlight));
    drawHouse(painter, low, *this, dragging_ == 0);
    drawHouse(painter, high, *this, dragging_ > 0);
}

void AcrRangeSlider::editLimit(bool lower, double value)
{
    const double gap = qMin(10.0, max_ - min_);
    if (lower) {
        const double upper = qMax(min_ + gap, hi_);
        setValues(qMin(value, upper - gap), upper);
    } else {
        const double bottom = qMin(max_ - gap, lo_);
        setValues(bottom, qMax(value, bottom + gap));
    }
}

void AcrRangeSlider::mousePressEvent(QMouseEvent* event)
{
    if (event->button() != Qt::LeftButton) {
        QWidget::mousePressEvent(event);
        return;
    }
    const int x = event->position().toPoint().x();
    const int low = xForValue(lo_);
    const int high = xForValue(hi_);
    if (low == high && qAbs(x - low) <= kHandleHalf) {
        // Wait for the drag direction to distinguish overlapping pointers.
        dragging_ = 2;
        lowField_->setFocus(Qt::MouseFocusReason);
        lowField_->selectAll();
        update();
        event->accept();
        return;
    }
    if (x > low + kHandleHalf && x < high - kHandleHalf) {
        dragging_ = 3;
        dragOrigin_ = valueForX(x);
        dragLo_ = lo_;
        dragWidth_ = qBound(qMin(10.0, max_ - min_), hi_ - lo_, max_ - min_);
        event->accept();
        return;
    }
    dragging_ = low == high ? int(x > low) : int(qAbs(x - high) < qAbs(x - low));
    mouseMoveEvent(event);
}

void AcrRangeSlider::mouseMoveEvent(QMouseEvent* event)
{
    if (dragging_ < 0) {
        QWidget::mouseMoveEvent(event);
        return;
    }
    const double next = valueForX(event->position().toPoint().x());
    if (dragging_ == 2) {
        if (next == lo_) {
            return;
        }
        dragging_ = next > lo_ ? 1 : 0;
    }
    if (dragging_ == 3) {
        const double start = qBound(min_, dragLo_ + next - dragOrigin_, max_ - dragWidth_);
        setValues(start, start + dragWidth_);
    } else {
        editLimit(dragging_ == 0, next);
    }
    auto* field = dragging_ == 0 ? lowField_ : highField_;
    field->setFocus(Qt::MouseFocusReason);
    field->selectAll();
    emit valueChanged();
    event->accept();
}

void AcrRangeSlider::mouseReleaseEvent(QMouseEvent* event)
{
    if (dragging_ >= 0) {
        dragging_ = -1;
        update();
        event->accept();
        return;
    }
    QWidget::mouseReleaseEvent(event);
}

AcrCombo::AcrCombo(const QString& label, const QStringList& items, const QString& value,
                   QWidget* parent)
    : QWidget(parent)
{
    auto* row = new QHBoxLayout(this);
    row->setContentsMargins(0, 0, 0, 0);
    row->addWidget(new QLabel(label, this));
    row->addStretch(1);
    combo_ = new QComboBox(this);
    combo_->setAccessibleName(label);
    combo_->addItems(items);
    setValue(value);
    row->addWidget(combo_);
    connect(combo_, &QComboBox::currentTextChanged, this, [this](const QString&) {
        emit valueChanged();
    });
}

QString AcrCombo::value() const
{
    return combo_->currentText();
}

void AcrCombo::setValue(const QString& value)
{
    int index = combo_->findText(value);
    if (index < 0) {
        index = combo_->findText(QString(value).remove(QChar('\0')));
    }
    if (index >= 0) {
        combo_->setCurrentIndex(index);
    }
}

AcrCheck::AcrCheck(const QString& label, bool checked, QWidget* parent)
    : QWidget(parent)
{
    auto* layout = new QVBoxLayout(this);
    layout->setContentsMargins(0, 0, 0, 0);
    box_ = new QCheckBox(label, this);
    box_->setChecked(checked);
    layout->addWidget(box_);
    connect(box_, &QCheckBox::toggled, this, &AcrCheck::toggled);
}

void AcrCheck::setChecked(bool checked)
{
    box_->setChecked(checked);
}

void AcrCheck::reloadChecked(bool checked)
{
    const bool blocked = box_->blockSignals(true);
    box_->setChecked(checked);
    box_->blockSignals(blocked);
}

QLabel* acrSection(const QString& text, QWidget* parent)
{
    auto* label = new QLabel(text, parent);
    QFont font = label->font();
    font.setBold(true);
    label->setFont(font);
    label->setAlignment(Qt::AlignHCenter);
    return label;
}

AcrPanel::AcrPanel(AcrSettings* settings, QWidget* parent) : QWidget(parent), settings_(settings)
{
    connect(this, &AcrPanel::changed, this, [this] {
        if (!toggling_)
            clearToggleState();
    });
}

void AcrPanel::clearToggleState()
{
    saved_.clear();
}

void AcrPanel::toggleDefaults()
{
    toggling_ = true;
    if (saved_.isEmpty()) {
        const auto present = settings_->keys();
        for (const auto& key : settingKeys_) {
            if (present.contains(key))
                saved_.insert(key, settings_->raw(key));
        }
        restoreDefaults();
    } else {
        for (auto it = saved_.cbegin(); it != saved_.cend(); ++it)
            settings_->setRaw(it.key(), it.value());
        clearToggleState();
        reloadFromSettings();
        emit changed();
    }
    toggling_ = false;
}

AcrSlider* AcrPanel::addSlider(QVBoxLayout* column, const QByteArray& key, const QString& label,
                               double minimum, double maximum, int decimals, double defaultValue,
                               const QList<QColor>& ramp)
{
    settingKeys_ << key;
    const QByteArray stored = settings_->raw(key);
    const double value = stored.isEmpty() ? defaultValue : stored.toDouble();
    auto* slider = new AcrSlider(label, minimum, maximum, value, decimals, this);
    slider->setObjectName(QString::fromLatin1(key));
    slider->setDefaultValue(defaultValue);
    slider->setRamp(ramp);
    connect(slider, &AcrSlider::valueChanged, this, [this, key, slider, decimals]() {
        if (decimals == 0) {
            settings_->setInt(key, static_cast<int>(std::lround(slider->value())));
        } else {
            settings_->setDouble(key, slider->value());
        }
        emit fieldEdited(key);
        emit changed();
    });
    column->addWidget(slider);
    return slider;
}

AcrRangeSlider* AcrPanel::addRangeSlider(QVBoxLayout* column, const QByteArray& keyLo,
                                         const QByteArray& keyHi, const QString& label,
                                         double minimum, double maximum, int decimals,
                                         double defaultLo, double defaultHi,
                                         const QList<QColor>& ramp)
{
    settingKeys_ << keyLo << keyHi;
    const QByteArray storedLo = settings_->raw(keyLo);
    const QByteArray storedHi = settings_->raw(keyHi);
    const double lo = storedLo.isEmpty() ? defaultLo : storedLo.toDouble();
    const double hi = storedHi.isEmpty() ? defaultHi : storedHi.toDouble();
    auto* slider = new AcrRangeSlider(label, minimum, maximum, lo, hi, decimals, this);
    slider->setObjectName(QString::fromLatin1(keyLo));
    slider->setBinding(keyHi, defaultLo, defaultHi);
    slider->setRamp(ramp);
    connect(slider, &AcrRangeSlider::valueChanged, this, [this, keyLo, keyHi, slider, decimals]() {
        if (decimals == 0) {
            settings_->setInt(keyLo, static_cast<int>(std::lround(slider->low())));
            settings_->setInt(keyHi, static_cast<int>(std::lround(slider->high())));
        } else {
            settings_->setDouble(keyLo, slider->low());
            settings_->setDouble(keyHi, slider->high());
        }
        emit changed();
    });
    column->addWidget(slider);
    return slider;
}

AcrCombo* AcrPanel::addCombo(QVBoxLayout* column, const QByteArray& key, const QString& label,
                             const QStringList& items, const QString& defaultValue)
{
    settingKeys_ << key;
    const QString value = settings_->textValue(key, defaultValue);
    auto* combo = new AcrCombo(label, items, value, this);
    combo->setObjectName(QString::fromLatin1(key));
    combo->setDefaultValue(defaultValue);
    connect(combo, &AcrCombo::valueChanged, this, [this, key, combo]() {
        settings_->setText(key, combo->value());
        emit fieldEdited(key);
        emit changed();
    });
    column->addWidget(combo);
    return combo;
}

AcrCombo* AcrPanel::addEnumCombo(QVBoxLayout* column, const QByteArray& key, const QString& label,
                                 const QList<AcrEnumItem>& items)
{
    settingKeys_ << key;
    QStringList labels;
    labels.reserve(items.size());
    for (const AcrEnumItem& item : items) {
        labels.append(item.label);
    }
    const QByteArray stored = settings_->raw(key);
    QString value;
    for (const AcrEnumItem& item : items) {
        if (item.code == stored) {
            value = item.label;
            break;
        }
    }
    auto* combo = new AcrCombo(label, labels, value, this);
    combo->setObjectName(QString::fromLatin1(key));
    combo->setEnumItems(items);
    if (!items.isEmpty()) {
        combo->setDefaultValue(items.first().label);
    }
    connect(combo, &AcrCombo::valueChanged, this, [this, key, combo, items]() {
        for (const AcrEnumItem& item : items) {
            if (item.label == combo->value()) {
                settings_->setRaw(key, item.code);
                break;
            }
        }
        emit fieldEdited(key);
        emit changed();
    });
    column->addWidget(combo);
    return combo;
}

AcrCheck* AcrPanel::addCheck(QVBoxLayout* column, const QByteArray& key, const QString& label,
                             bool defaultValue)
{
    settingKeys_ << key;
    const bool checked = settings_->boolValue(key, defaultValue);
    auto* check = new AcrCheck(label, checked, this);
    check->setObjectName(QString::fromLatin1(key));
    check->setDefaultChecked(defaultValue);
    connect(check, &AcrCheck::toggled, this, [this, key](bool on) {
        settings_->setBool(key, on);
        emit changed();
    });
    column->addWidget(check);
    return check;
}

void AcrPanel::addSection(QVBoxLayout* column, const QString& text)
{
    addSeparator(column);
    column->addWidget(acrSection(text, this));
}

void AcrPanel::addSeparator(QVBoxLayout* column)
{
    auto* line = new QFrame(this);
    line->setObjectName(QStringLiteral("acrSeparator"));
    line->setFixedHeight(1);
    column->addWidget(line);
}

void AcrCombo::reloadFromStored(const QByteArray& raw)
{
    const auto assign = [this](const QString& text) {
        const bool blocked = combo_->blockSignals(true);
        setValue(text);
        combo_->blockSignals(blocked);
    };
    if (!raw.isEmpty()) {
        for (const AcrEnumItem& item : enumItems_) {
            if (item.code == raw) {
                assign(item.label);
                return;
            }
        }
        if (enumItems_.isEmpty()) {
            assign(QString::fromUtf8(raw).remove(QChar::Null));
            return;
        }
    }
    if (!defaultValue_.isEmpty()) {
        assign(defaultValue_);
    } else if (combo_ && combo_->count() > 0) {
        const bool blocked = combo_->blockSignals(true);
        combo_->setCurrentIndex(0);
        combo_->blockSignals(blocked);
    }
}

void AcrPanel::restoreDefaults()
{
    for (const auto& key : settingKeys_) {
        settings_->remove(key);
    }
    reloadFromSettings();
    emit changed();
}

void AcrPanel::reloadFromSettings()
{
    if (!settings_) {
        return;
    }
    for (AcrSlider* slider : findChildren<AcrSlider*>()) {
        const QByteArray key = slider->objectName().toLatin1();
        const QByteArray raw = settings_->raw(key);
        if (raw.isEmpty()) {
            slider->setValue(slider->defaultValue());
            continue;
        }
        bool ok = false;
        const double value = raw.toDouble(&ok);
        if (ok) {
            slider->setValue(value);
        }
    }
    for (AcrRangeSlider* slider : findChildren<AcrRangeSlider*>()) {
        const QByteArray loRaw = settings_->raw(slider->objectName().toLatin1());
        const QByteArray hiRaw = settings_->raw(slider->highKey());
        const double lo = loRaw.isEmpty() ? slider->defaultLow() : loRaw.toDouble();
        const double hi = hiRaw.isEmpty() ? slider->defaultHigh() : hiRaw.toDouble();
        slider->setValues(lo, hi);
    }
    for (AcrCombo* combo : findChildren<AcrCombo*>()) {
        combo->reloadFromStored(settings_->raw(combo->objectName().toLatin1()));
    }
    for (AcrCheck* check : findChildren<AcrCheck*>()) {
        const QByteArray raw = settings_->raw(check->objectName().toLatin1());
        check->reloadChecked(raw.isEmpty() ? check->defaultChecked() : raw.toInt() != 0);
    }
}

} // namespace pictura

#include "moc_acr_controls.cpp"
