#include "accessibility.h"
#include <QtGui/QKeyEvent>
#include "acr_panels.h"
#include <QtCore/QSignalBlocker>
#include <QtWidgets/QFormLayout>
#include "acr_histogram.h"
#include "acr_settings.h"
#include "panels/curve_widget.h"
#include "theme.h"

#include <QtCore/QPointF>
#include <QtCore/QStringList>
#include <QtCore/QVector>
#include <QtGui/QMouseEvent>
#include <QtGui/QPainter>
#include <QtGui/QPalette>
#include <QtGui/QPolygonF>
#include <QtWidgets/QComboBox>
#include <QtWidgets/QLabel>
#include <QtWidgets/QTabWidget>
#include <QtWidgets/QVBoxLayout>

#include <cmath>
#include <functional>

namespace pictura {

namespace {
QByteArray curveKeyForChannel(int channel)
{
    if (channel == 1) {
        return acr::CurveRed;
    }
    if (channel == 2) {
        return acr::CurveGreen;
    }
    if (channel == 3) {
        return acr::CurveBlue;
    }
    return acr::CurveRgb;
}

QList<int> curvePreset(int preset)
{
    if (preset == 1) {
        return {0, 0, 64, 48, 128, 140, 192, 205, 255, 255};
    }
    if (preset == 2) {
        return {0, 0, 64, 32, 128, 160, 192, 224, 255, 255};
    }
    return {0, 0, 255, 255};
}

// The flat `[in, out, ...]` curve as the widget's `"x,y x,y …"` text.
QString curveText(const QList<int>& curve)
{
    QStringList pairs;
    for (int i = 0; i + 1 < curve.size(); i += 2) {
        pairs << QStringLiteral("%1,%2").arg(curve[i]).arg(curve[i + 1]);
    }
    return pairs.join(QLatin1Char(' '));
}

QList<int> curveFromText(const QString& text)
{
    QList<int> curve;
    for (const QString& pair : text.split(QLatin1Char(' '), Qt::SkipEmptyParts)) {
        const QStringList xy = pair.split(QLatin1Char(','));
        if (xy.size() == 2) {
            curve << xy[0].toInt() << xy[1].toInt();
        }
    }
    return curve;
}

void stylePage(QWidget* page)
{
    page->setAutoFillBackground(true);
    QPalette palette = page->palette();
    palette.setColor(QPalette::Window, Theme::tokenColor(QStringLiteral("surface-recessed")));
    page->setPalette(palette);
}
} // namespace

class AcrParamCurveGraph : public QWidget {
public:
    explicit AcrParamCurveGraph(QWidget* parent) : QWidget(parent)
    {
        setFocusPolicy(Qt::StrongFocus);
        setMouseTracking(true);
        accessibility::setPaintedRole(this, QAccessible::Chart);
        setAccessibleName(tr("Tone curve region splits"));
        setMinimumSize(210, 220);
        QSizePolicy policy(QSizePolicy::Expanding, QSizePolicy::Fixed);
        policy.setHeightForWidth(true);
        setSizePolicy(policy);
        plot_->useRawStyle(false);
        plot_->useStretchLayout();
        plot_->setFocusPolicy(Qt::NoFocus);
        plot_->setAttribute(Qt::WA_TransparentForMouseEvents);
        readout_->setObjectName(QStringLiteral("acrSplitValue"));
        readout_->setWindowFlags(Qt::ToolTip | Qt::FramelessWindowHint);
        readout_->setAttribute(Qt::WA_ShowWithoutActivating);
        readout_->setAttribute(Qt::WA_TransparentForMouseEvents);
        readout_->setMargin(2);
        readout_->setAutoFillBackground(true);
    }

    QSize sizeHint() const override { return {268, heightForWidth(268)}; }
    int heightForWidth(int w) const override { return w + 10; }

    void setResponse(const AcrSettings& settings)
    {
        // Keep the four raised-cosine regions aligned with tone_curve::parametric.
        const int boundaries[] = {0, splits_[0], splits_[1], splits_[2], 100};
        const int values[] = {
            settings.intValue(acr::ParamShadows), settings.intValue(acr::ParamDarks),
            settings.intValue(acr::ParamLights), settings.intValue(acr::ParamHighlights)};
        QVector<QPointF> points;
        for (int i = 0; i < 256; ++i) {
            const double x = i / 255.0;
            double y = x;
            for (int j = 0; j < 4; ++j) {
                const double distance = std::abs(x - (boundaries[j] + boundaries[j + 1]) / 200.0);
                if (distance < 0.25)
                    y += 0.00075 * values[j] * (1.0 + std::cos(4.0 * 3.141592653589793 * distance));
            }
            points.append(QPointF(x, qBound(0.0, y, 1.0)));
        }
        plot_->setPoints(points);
    }
    void setHistogram(const std::array<int, 256>& bins) { plot_->setBins(bins); }

    void setRegions(int shadow, int mid, int highlight)
    {
        splits_[1] = qBound(2 + gap, mid, 98 - gap);
        splits_[0] = qBound(2, shadow, splits_[1] - gap);
        splits_[2] = qBound(splits_[1] + gap, highlight, 98);
        readout_->hide();
        update();
    }

    std::function<void(int, int, int)> regionsChanged;

protected:
    void resizeEvent(QResizeEvent*) override
    {
        plot_->setGeometry(0, 0, width(), height() - 10);
    }

    void paintEvent(QPaintEvent*) override
    {
        QPainter painter(this);
        painter.setRenderHint(QPainter::Antialiasing);
        for (int i = 0; i < 3; ++i) {
            painter.save();
            painter.translate(handle(i));
            painter.setBrush(dragging_ == i ? QColor(Qt::white) : Theme::rawCurve.handle);
            painter.setPen(Qt::black);
            painter.drawPolygon(QPolygonF{{0, -4}, {4, 0}, {4, 4}, {-4, 4}, {-4, 0}});
            if (hasFocus() && selected_ == i) {
                painter.setPen(Theme::tokenColor(QStringLiteral("content-control")));
                painter.drawLine(-4, 6, 4, 6);
            }
            painter.restore();
        }
    }

    void keyPressEvent(QKeyEvent* event) override
    {
        switch (event->key()) {
        case Qt::Key_Up: selected_ = (selected_ + 1) % 3; break;
        case Qt::Key_Down: selected_ = (selected_ + 2) % 3; break;
        case Qt::Key_Left: moveSelected(splits_[selected_] - 1); break;
        case Qt::Key_Right: moveSelected(splits_[selected_] + 1); break;
        default: return QWidget::keyPressEvent(event);
        }
        showValue(selected_);
        update();
    }

    void mousePressEvent(QMouseEvent* event) override
    {
        if (event->button() != Qt::LeftButton)
            return;
        dragging_ = hit(event->position().toPoint());
        if (dragging_ >= 0) {
            selected_ = dragging_;
            showValue(selected_);
            update();
        }
    }

    void mouseMoveEvent(QMouseEvent* event) override
    {
        if (dragging_ >= 0) {
            moveSelected(qRound((event->position().x() - 5) * 100 / (width() - 10)));
            showValue(selected_);
        } else {
            showValue(hit(event->position().toPoint()));
        }
    }

    void mouseReleaseEvent(QMouseEvent* event) override
    {
        dragging_ = -1;
        showValue(hit(event->position().toPoint()));
        update();
    }

    void leaveEvent(QEvent*) override
    {
        if (dragging_ < 0)
            readout_->hide();
    }

    void focusOutEvent(QFocusEvent*) override
    {
        readout_->hide();
        update();
    }

    void hideEvent(QHideEvent*) override { readout_->hide(); }

private:
    QPoint handle(int i) const
    {
        return {5 + qRound(splits_[i] * (width() - 10) / 100.0), height() - 8};
    }

    int hit(QPoint pos) const
    {
        for (int i = 0; i < 3; ++i) {
            const QPoint delta = pos - handle(i);
            if (qAbs(delta.x()) <= 4 && qAbs(delta.y()) <= 6)
                return i;
        }
        return -1;
    }

    void showValue(int i)
    {
        if (i < 0) {
            readout_->hide();
            return;
        }
        readout_->setText(QString::number(splits_[i]));
        readout_->adjustSize();
        readout_->move(mapToGlobal(handle(i) + QPoint(7, -readout_->height())));
        readout_->show();
        setAccessibleDescription(tr("Split %1 at %2%").arg(i + 1).arg(splits_[i]));
    }

    void moveSelected(int value)
    {
        const int lo = selected_ == 0 ? 2 : splits_[selected_ - 1] + gap;
        const int hi = selected_ == 2 ? 98 : splits_[selected_ + 1] - gap;
        const int next = qBound(lo, value, hi);
        if (next != splits_[selected_]) {
            splits_[selected_] = next;
            regionsChanged(splits_[0], splits_[1], splits_[2]);
            update();
        }
    }

    // Five percent leaves ten pixels between centres even on the minimum 200px plot.
    static constexpr int gap = 5;
    CurveWidget* plot_ = new CurveWidget(this);
    QLabel* readout_ = new QLabel(this);
    int splits_[3] = {25, 50, 75};
    int selected_ = 0;
    int dragging_ = -1;
};

AcrToneCurvePanel::AcrToneCurvePanel(AcrSettings* settings, QWidget* parent)
    : AcrPanel(settings, parent)
{
    settingKeys_ << acr::CurveRgb << acr::CurveRed << acr::CurveGreen << acr::CurveBlue;
    auto* column = new QVBoxLayout(this);
    column->setContentsMargins(0, 0, 0, 0);

    auto* subtabs = new QTabWidget(this);
    subtabs->setObjectName(QStringLiteral("acrToneCurveTabs"));

    auto* param = new QWidget(this);
    stylePage(param);
    auto* paramColumn = new QVBoxLayout(param);
    paramColumn->setContentsMargins(0, 0, 0, 0);

    graph_ = new AcrParamCurveGraph(param);
    graph_->setObjectName(QStringLiteral("acrCurveGraph"));
    settingKeys_ << acr::SplitShadow << acr::SplitMid << acr::SplitHighlight;
    graph_->regionsChanged = [this](int shadow, int mid, int highlight) {
        settings_->setInt(acr::SplitShadow, shadow);
        settings_->setInt(acr::SplitMid, mid);
        settings_->setInt(acr::SplitHighlight, highlight);
        emit changed();
    };
    paramColumn->addWidget(graph_);
    const auto toneSlider = [this, paramColumn](const QByteArray& key, const QString& label) {
        addSlider(paramColumn, key, label, -100, 100, 0, 0, {Qt::black, Qt::white})
            ->setValueFill(false);
    };
    toneSlider(acr::ParamHighlights, tr("Highlights"));
    toneSlider(acr::ParamLights, tr("Lights"));
    toneSlider(acr::ParamDarks, tr("Darks"));
    toneSlider(acr::ParamShadows, tr("Shadows"));
    paramColumn->addStretch(1);
    subtabs->addTab(param, tr("Parametric"));

    auto* point = new QWidget(this);
    stylePage(point);
    auto* pointColumn = new QVBoxLayout(point);
    pointColumn->setContentsMargins(0, 0, 0, 0);
    auto* form = new QFormLayout;
    form->setFieldGrowthPolicy(QFormLayout::AllNonFixedFieldsGrow);
    curve_ = new QComboBox(point);
    curve_->setObjectName(QStringLiteral("acrCurve"));
    curve_->addItems({tr("Linear"), tr("Medium Contrast"), tr("Strong Contrast"), tr("Custom")});
    form->addRow(tr("Curve:"), curve_);
    channel_ = new QComboBox(point);
    channel_->setObjectName(QStringLiteral("acrChannel"));
    channel_->addItems({tr("RGB"), tr("Red"), tr("Green"), tr("Blue")});
    form->addRow(tr("Channel:"), channel_);
    pointColumn->addLayout(form);

    editor_ = new CurveWidget(point);
    editor_->setObjectName(QStringLiteral("acrCurveWidget"));
    editor_->useRawStyle();
    editor_->useSquareLayout();
    editor_->enableCurvesControls();
    pointColumn->addWidget(editor_);

    auto* fields = new QHBoxLayout;
    fields->addStretch();
    const auto coordinate = [fields, point](const QString& name, const QString& text) {
        auto* field = new AcrValueField(point);
        field->setObjectName(name);
        field->setAccessibleName(text);
        field->setDecimals(0);
        field->setRange(0, 255);
        field->setButtonSymbols(QAbstractSpinBox::NoButtons);
        field->setFrame(false);
        field->setFixedWidth(40);
        auto* label = new QLabel(text, point);
        label->setBuddy(field);
        fields->addWidget(label);
        fields->addWidget(field);
        return field;
    };
    input_ = coordinate(QStringLiteral("acrCurveInput"), tr("Input:"));
    output_ = coordinate(QStringLiteral("acrCurveOutput"), tr("Output:"));
    fields->addStretch();
    pointColumn->addLayout(fields);
    pointColumn->addStretch(1);
    subtabs->addTab(point, tr("Point"));
    column->addWidget(subtabs);

    connect(channel_, &QComboBox::currentIndexChanged, this, &AcrToneCurvePanel::reloadCurve);
    connect(curve_, &QComboBox::currentIndexChanged, this, [this](int preset) {
        if (preset == 3)
            return;
        settings_->setCurve(curveKeyForChannel(channel_->currentIndex()), curvePreset(preset));
        reloadCurve();
        emit changed();
    });
    connect(editor_, &CurveWidget::curveChanged, this, [this]() {
        settings_->setCurve(curveKeyForChannel(channel_->currentIndex()),
                            curveFromText(editor_->pointsText()));
        curve_->setCurrentIndex(3);
        syncFields();
        emit changed();
    });
    connect(editor_, &CurveWidget::selectionChanged, this, &AcrToneCurvePanel::syncFields);
    const auto movePoint = [this]() {
        editor_->moveSelected(qRound(input_->value()), qRound(output_->value()));
    };
    connect(input_, &QDoubleSpinBox::valueChanged, this, movePoint);
    connect(output_, &QDoubleSpinBox::valueChanged, this, movePoint);
    connect(this,&AcrPanel::changed,this,[this]{graph_->setResponse(*settings_);});
    reloadFromSettings();
}

void AcrToneCurvePanel::syncFields()
{
    const QSignalBlocker blockInput(input_);
    const QSignalBlocker blockOutput(output_);
    const auto points = editor_->points();
    const int i = editor_->selected();
    const bool active = i >= 0 && i < points.size();
    input_->setEnabled(active);
    output_->setEnabled(active);
    if (active) {
        const int lo = i == 0 ? 0 : qRound(points[i - 1].x() * 255) + 1;
        const int hi = i + 1 == points.size() ? 255 : qRound(points[i + 1].x() * 255) - 1;
        if (input_->minimum() != lo || input_->maximum() != hi)
            input_->setRange(lo, hi);
        const int in = qRound(points[i].x() * 255);
        const int out = qRound(points[i].y() * 255);
        // Keep the insertion cursor intact during a multi-digit edit.
        if (input_->value() != in || input_->text().isEmpty())
            input_->setValue(in);
        if (output_->value() != out || output_->text().isEmpty())
            output_->setValue(out);
    } else {
        input_->clear();
        output_->clear();
    }
}

void AcrToneCurvePanel::reloadCurve()
{
    auto points = settings_->curveValue(curveKeyForChannel(channel_->currentIndex()));
    if (points.isEmpty())
        points = curvePreset(0);
    const QSignalBlocker block(curve_);
    int preset = 0;
    while (preset < 3 && points != curvePreset(preset))
        ++preset;
    curve_->setCurrentIndex(preset);
    editor_->setPointsText(curveText(points));
    syncFields();
}

void AcrToneCurvePanel::setPreviewBins(const QVector<quint32>& histogram)
{
    std::array<int, 256> bins{};
    if (histogram.size() == 1024) {
        for (int i = 0; i < 256; ++i) bins[i] = int(histogram[768 + i]);
    }
    graph_->setHistogram(bins);
    editor_->setBins(bins);
}

void AcrToneCurvePanel::reloadFromSettings()
{
    AcrPanel::reloadFromSettings();
    graph_->setRegions(settings_->intValue(acr::SplitShadow, 25),
                       settings_->intValue(acr::SplitMid, 50),
                       settings_->intValue(acr::SplitHighlight, 75));
    graph_->setResponse(*settings_);
    reloadCurve();
}

} // namespace pictura
