#include "adjustment_controls.h"

#include "adjustment_dialog.h"

#include "color_picker_dialog.h"
#include "curve_widget.h"
#include "curves_controls.h"
#include "histogram_panel.h"
#include "ramp_slider.h"
#include "icons.h"
#include "levels_dialog.h"
#include "theme.h"

#include "api/filters_bridge.h"

#include <QtGui/QPainter>
#include <QtWidgets/QCheckBox>
#include <QtWidgets/QComboBox>
#include <QtWidgets/QDoubleSpinBox>
#include <QtWidgets/QHBoxLayout>
#include <QtWidgets/QLabel>
#include <QtWidgets/QPushButton>
#include <QtWidgets/QRadioButton>
#include <QtWidgets/QSlider>
#include <QtWidgets/QSpinBox>
#include <QtWidgets/QToolButton>
#include <QtWidgets/QVBoxLayout>

#include <algorithm>
#include <cmath>
#include <memory>
#include <utility>

namespace pictura {

namespace {

QIcon swatch(const QColor& color)
{
    QPixmap pixmap(16, 16);
    pixmap.fill(color);
    QPainter p(&pixmap);
    p.setPen(QColor(0, 0, 0, 160));
    p.drawRect(pixmap.rect().adjusted(0, 0, -1, -1));
    return QIcon(pixmap);
}

// A label and a control on one line.
QWidget* labelled(const QString& label, QWidget* control)
{
    auto* container = new QWidget();
    auto* row = new QHBoxLayout(container);
    row->setContentsMargins(0, 0, 0, 0);
    row->addWidget(new QLabel(label + QLatin1Char(':'), container));
    control->setParent(container);
    row->addWidget(control, 1);
    return container;
}

} // namespace

AdjustmentControls::AdjustmentControls(QWidget* parent)
    : QWidget(parent)
{
    layout_ = new QVBoxLayout(this);
    layout_->setContentsMargins(0, 0, 0, 0);
    layout_->addStretch(1);
}

void AdjustmentControls::setPage(const QStringList& page, bool holdValues)
{
    // Rebuild only for another set of controls; otherwise reload the values,
    // except mid-gesture, when the controls lead.
    QString signature;
    for (const QString& line : page) {
        signature += line.section(QLatin1Char('\t'), 0, 1) + QLatin1Char('\n');
    }
    if (signature != signature_) {
        build(page);
        signature_ = signature;
    } else if (!holdValues) {
        load(page);
    }
    if (levelsRefresh_) levelsRefresh_();
}

void AdjustmentControls::refreshThresholdHistogram(const PictureView& view, const QString& path)
{
    if (!thresholdHistogram_) {
        return;
    }
    const auto counts = image_adjustment_threshold_histogram(view, path);
    QVector<quint32> bins;
    bins.reserve(qsizetype(counts.size()));
    for (auto count : counts) {
        bins.append(count);
    }
    thresholdHistogram_->setSeries(
        {{bins, Theme::tokenColor(QStringLiteral("graph-axis"))}}, false);
}

void AdjustmentControls::insert(QWidget* widget)
{
    layout_->removeWidget(widget);
    layout_->insertWidget(layout_->count() - 1, widget);
}

void AdjustmentControls::clear()
{
    if (curvesAutoButton_ && isAncestorOf(curvesAutoButton_)) {
        curvesAutoButton_->setParent(parentWidget());
    }
    while (layout_->count() > 1) {
        QLayoutItem* item = layout_->takeAt(0);
        delete item->widget();
        delete item;
    }
    reloadGradient_ = {};
    mixerTotal_ = nullptr;
    spectrum_ = nullptr;
    rows_.clear();
    groups_ = nullptr;
    curves_ = nullptr;
    thresholdHistogram_ = nullptr;
    levelsRefresh_ = {};
}

void AdjustmentControls::build(const QStringList& page)
{
    clear();
    const bool threshold = page.contains(QStringLiteral("threshold-histogram"));
    loading_ = true;
    for (const QString& line : page) {
        const QStringList cells = line.split(QLatin1Char('\t'));
        const QString& kind = cells.at(0);
        if (kind == QLatin1String("title")) {
            title_ = cells.value(1);
        } else if (kind == QLatin1String("note")) {
            if (properties_ && title_ == QLatin1String("Gradient Map")) {
                addGradientMap();
                continue;
            }
            auto* note = new QLabel(cells.value(1));
            if (properties_) {
                note->setAlignment(Qt::AlignCenter);
                note->setContentsMargins(0, 16, 0, 0);
                QFont font = note->font();
                font.setItalic(true);
                note->setFont(font);
            }
            note->setWordWrap(true);
            note->setEnabled(properties_);
            insert(note);
        } else if (kind == QLatin1String("groups")) {
            groups_ = new QComboBox();
            groups_->setObjectName(QStringLiteral("adjustmentGroup"));
            groups_->addItems(cells.value(1).split(QLatin1Char('|')));
            QString caption;
            if (properties_) {
                groups_->setSizeAdjustPolicy(QComboBox::AdjustToMinimumContentsLengthWithIcon);
                if (title_ == QLatin1String("Color Balance")) caption = tr("Tone");
                if (title_ == QLatin1String("Channel Mixer")) caption = tr("Output Channel");
                if (title_ == QLatin1String("Selective Color")) caption = tr("Colors");
            }
            groups_->setAccessibleName(caption.isEmpty() ? tr("Channel") : caption);
            insert(caption.isEmpty() ? static_cast<QWidget*>(groups_) : labelled(caption, groups_));
            connect(groups_, &QComboBox::currentIndexChanged, this,
                    &AdjustmentControls::showGroup);
        } else if (kind == QLatin1String("curves")) {
            addCurves();
        } else if (kind == QLatin1String("slider")) {
            addSlider(cells, threshold);
        } else if (kind == QLatin1String("check")) {
            addCheck(cells);
        } else if (kind == QLatin1String("choice")) {
            addChoice(cells);
        } else if (kind == QLatin1String("color")) {
            if (properties_ && title_ == QLatin1String("Photo Filter")) addPhotoFilter(cells);
            else addColor(cells);
        }
    }
    if (title_ == QLatin1String("Levels")) {
        addLevelsHandles();
    }
    if (properties_) arrangeProperties();
    showGroup(groups_ ? groups_->currentIndex() : 0);
    loading_ = false;
}

void AdjustmentControls::load(const QStringList& page)
{
    loading_ = true;
    for (const QString& line : page) {
        const QStringList cells = line.split(QLatin1Char('\t'));
        for (Row& row : rows_) {
            if (cells.size() > 7 && row.key == cells.at(1) && row.range) {
                row.range(cells.at(6).toDouble(), cells.at(7).toDouble());
            }
            if (cells.size() > 4 && row.key == cells.at(1) && row.load) {
                row.load(cells.at(4).toDouble());
            }
        }
    }
    loadCurve();
    refreshReadouts();
    loading_ = false;
}

void AdjustmentControls::addSlider(const QStringList& cells, bool threshold)
{
    const QString key = cells.value(1);
    const int decimals = cells.value(8).toInt();
    const double factor = std::pow(10.0, decimals);
    auto* holder = new QWidget();
    auto* column = new QVBoxLayout(holder);
    column->setContentsMargins(0, 0, 0, 4);
    auto* spin = new QDoubleSpinBox();
    spin->setDecimals(decimals);
    spin->setRange(cells.value(6).toDouble(), cells.value(7).toDouble());
    spin->setKeyboardTracking(false);
    // CS6's value row, as every Adjustments dialog lays it out: the label,
    // then a fixed-width field at the right, over the slider.
    spin->setObjectName(QStringLiteral("adjustmentField.") + key);
    spin->setAccessibleName(cells.value(2));
    if (properties_) {
        spin->setButtonSymbols(QAbstractSpinBox::NoButtons);
        spin->setFixedWidth(qMax(44, spin->sizeHint().width()));
        column->setSpacing(1);
        column->setContentsMargins(0, 0, 0, 0);
    } else {
        spin->setFixedWidth(AdjustmentDialog::kFieldWidth);
    }
    const bool levels = properties_ && title_ == QLatin1String("Levels");
    const bool balance = properties_ && title_ == QLatin1String("Color Balance");
    auto* head = new QHBoxLayout;
    if (!levels) {
        const auto label = cells.value(2);
        head->addWidget(new QLabel(balance ? label.section(QLatin1Char('/'), 0, 0).trimmed()
                                          : label + QLatin1Char(':'), holder));
        head->addStretch(1);
        if (balance) head->addWidget(new QLabel(label.section(QLatin1Char('/'), 1).trimmed(), holder));
    }
    if (!balance) head->addWidget(spin);
    QString unit = cells.value(9);
    if (properties_ && (title_ == QLatin1String("Channel Mixer")
                        || title_ == QLatin1String("Selective Color")
                        || title_ == QLatin1String("Photo Filter"))) unit = QStringLiteral("%");
    if (!unit.isEmpty()) {
        auto* label = new QLabel(unit, holder);
        label->setObjectName(QStringLiteral("adjustmentUnit"));
        head->addWidget(label);
    }
    if (!threshold || !properties_) column->addLayout(head);
    if (threshold) {
        thresholdHistogram_ = new HistogramView(holder);
        thresholdHistogram_->setObjectName(QStringLiteral("thresholdHistogram"));
        thresholdHistogram_->setAccessibleName(tr("Luminance"));
        thresholdHistogram_->setMinimumHeight(properties_ ? 100 : 64);
        column->addWidget(thresholdHistogram_);
    }
    auto* slider = new RampSlider(holder);
    slider->setAccessibleName(cells.value(2));
    if (properties_) slider->setCompactTrack(true);
    slider->setObjectName(QStringLiteral("adjustmentSlider.") + key);
    slider->setRange(qRound(spin->minimum() * factor), qRound(spin->maximum() * factor));
    if (levels) {
        slider->hide();
    } else {
        column->addWidget(slider);
    }
    if (threshold && properties_) column->addLayout(head);
    if (balance) {
        auto* pair = new QWidget();
        auto* layout = new QHBoxLayout(pair);
        layout->setContentsMargins(0, 0, 0, 0);
        layout->addWidget(holder, 1);
        layout->addWidget(spin);
        holder = pair;
    }
    insert(holder);

    const auto load = [slider, spin, factor](double v) {
        const QSignalBlocker a(slider);
        const QSignalBlocker b(spin);
        spin->setValue(v);
        slider->setValue(qRound(v * factor));
    };
    load(cells.value(4).toDouble());
    connect(slider, &QSlider::valueChanged, this, [this, key, spin, factor](int v) {
        const QSignalBlocker block(spin);
        spin->setValue(v / factor);
        refreshReadouts();
        if (!loading_) {
            emit valueChanged(key, v / factor);
        }
    });
    connect(slider, &QSlider::sliderReleased, this, &AdjustmentControls::gestureEnded);
    connect(spin, &QDoubleSpinBox::valueChanged, this, [this, key, slider, factor](double v) {
        const QSignalBlocker block(slider);
        slider->setValue(qRound(v * factor));
        if (levelsRefresh_) levelsRefresh_();
        refreshReadouts();
        if (!loading_) {
            emit valueChanged(key, v);
        }
    });
    const auto range = [slider, spin, factor](double min, double max) {
        const QSignalBlocker a(slider);
        const QSignalBlocker b(spin);
        spin->setRange(min, max);
        slider->setRange(qRound(min * factor), qRound(max * factor));
    };
    rows_.push_back({key, cells.value(3).toInt(), holder, slider, load, range});
}

void AdjustmentControls::addCheck(const QStringList& cells)
{
    const QString key = cells.value(1);
    auto* box = new QCheckBox(cells.value(2));
    box->setObjectName(QStringLiteral("adjustmentCheck.") + key);
    const auto load = [box](double v) {
        const QSignalBlocker block(box);
        box->setChecked(v != 0.0);
    };
    load(cells.value(4).toDouble());
    connect(box, &QCheckBox::toggled, this, [this, key](bool on) {
        if (!loading_) {
            emit valueChanged(key, on ? 1.0 : 0.0);
            emit gestureEnded();
        }
    });
    insert(box);
    rows_.push_back({key, cells.value(3).toInt(), box, box, load});
}

void AdjustmentControls::addChoice(const QStringList& cells)
{
    const QString key = cells.value(1);
    auto* combo = new QComboBox();
    combo->setAccessibleName(cells.value(2));
    combo->setObjectName(QStringLiteral("adjustmentChoice.") + key);
    combo->addItems(cells.value(6).split(QLatin1Char('|')));
    QWidget* container = nullptr;
    QList<QRadioButton*> methods;
    if (properties_ && key == QLatin1String("method")) {
        container = new QWidget();
        auto* line = new QHBoxLayout(container);
        line->setContentsMargins(0, 0, 0, 0);
        line->addStretch();
        // Keep the descriptor's choice and its preset loading on one model.
        combo->setParent(container);
        combo->hide();
        for (int i = 0; i < combo->count(); ++i) {
            auto* radio = new QRadioButton(combo->itemText(i), container);
            methods.append(radio);
            line->addWidget(radio);
            connect(radio, &QRadioButton::clicked, combo, [combo, i] { combo->setCurrentIndex(i); });
            connect(combo, &QComboBox::currentIndexChanged, radio, [radio, i](int selected) {
                if (selected == i) radio->setChecked(true);
            });
        }
        line->addStretch();
    } else {
        container = labelled(cells.value(2), combo);
    }
    const auto load = [combo, methods](double v) {
        const QSignalBlocker block(combo);
        combo->setCurrentIndex(int(v));
        if (auto* radio = methods.value(int(v))) radio->setChecked(true);
    };
    load(cells.value(4).toDouble());
    connect(combo, &QComboBox::currentIndexChanged, this, [this, key](int i) {
        if (!loading_) {
            emit valueChanged(key, i);
            emit gestureEnded();
        }
    });
    insert(container);
    rows_.push_back({key, cells.value(3).toInt(), container, combo, load});
}

void AdjustmentControls::addColor(const QStringList& cells)
{
    const QString key = cells.value(1);
    auto* button = new QToolButton();
    button->setObjectName(QStringLiteral("adjustmentColor.") + key);
    button->setAutoRaise(true);
    QWidget* container = labelled(cells.value(2), button);
    auto color = std::make_shared<QColor>();
    const auto load = [button, color](double v) {
        *color = QColor::fromRgb(QRgb(uint(v)) | 0xff000000u);
        button->setIcon(swatch(*color));
    };
    load(cells.value(4).toDouble());
    connect(button, &QToolButton::clicked, this, [this, key, color, load]() {
        const QColor picked = ColorPickerDialog::getColor(*color, this, QStringLiteral("Color"));
        if (picked.isValid()) {
            const double rgb = double(picked.rgb() & 0xffffffu);
            load(rgb);
            emit valueChanged(key, rgb);
            emit gestureEnded();
        }
    });
    insert(container);
    rows_.push_back({key, cells.value(3).toInt(), container, button, load});
}

void AdjustmentControls::addLevelsHandles()
{
    auto* holder = new QWidget(this);
    auto* outer = new QHBoxLayout(holder);
    outer->setContentsMargins(0, 0, 0, 0);
    auto* layout = new QVBoxLayout;
    auto* pointRow = properties_ ? static_cast<QBoxLayout*>(new QVBoxLayout) : new QHBoxLayout;
    if (properties_) {
        pointRow->setSpacing(1);
        outer->addLayout(pointRow);
        layout->setSpacing(2);
        auto* channel = new QHBoxLayout;
        channel->addWidget(groups_, 1);
        if (curvesAutoButton_) channel->addWidget(curvesAutoButton_);
        layout->addLayout(channel);
        pointRow->addSpacing(30);
    } else {
        layout->addLayout(pointRow);
    }
    outer->addLayout(layout, 1);
    const QStringList pointNames{tr("Black point"), tr("Gray point"), tr("White point")};
    for (int point = 0; point < 3; ++point) {
        auto* button = new QToolButton(holder);
        button->setObjectName(QStringLiteral("propertiesLevelsPoint%1").arg(point));
        button->setText(pointNames[point]);
        button->setAccessibleName(pointNames[point]);
        if (properties_) {
            const QStringList icons{QStringLiteral("curves.blackPoint"), QStringLiteral("curves.grayPoint"),
                                    QStringLiteral("curves.whitePoint")};
            button->setIcon(icon(icons.at(point)));
            button->setToolTip(pointNames.at(point));
        }
        pointRow->addWidget(button);
        connect(button, &QToolButton::clicked, this, [this, point] { emit levelsPickRequested(point); });
    }
    if (properties_) pointRow->addStretch();
    auto* histogram = new LevelsStrip(false, properties_ ? 80 : 100, holder, properties_);
    histogram->setObjectName(QStringLiteral("propertiesLevelsHistogram"));
    layout->addWidget(histogram);
    auto* input = new TriangleSlider(3, holder);
    input->setObjectName(QStringLiteral("propertiesLevelsInput"));
    input->setColor(0, Qt::black);
    input->setColor(1, QColor(128, 128, 128));
    input->setColor(2, Qt::white);
    layout->addWidget(input);
    auto* ramp = new LevelsStrip(true, 16, holder);
    layout->addWidget(ramp);
    auto* output = new TriangleSlider(2, holder);
    output->setObjectName(QStringLiteral("propertiesLevelsOutput"));
    output->setColor(0, Qt::black);
    output->setColor(1, Qt::white);
    layout->addWidget(output);
    if (properties_) {
        const auto fields = [this](const QStringList& keys) {
            auto* line = new QHBoxLayout;
            line->setSpacing(4);
            if (keys.size() == 2) {
                line->addStretch();
                line->addWidget(new QLabel(tr("Output Levels:")));
            }
            for (const auto& key : keys) {
                if (keys.size() == 3 && key != keys.first()) line->addStretch();
                for (const Row& row : rows_) {
                    if (row.key.section(QLatin1Char('.'), -1) == key)
                        line->addWidget(row.widget);
                }
            }
            if (keys.size() == 2) line->addStretch();
            return line;
        };
        layout->insertLayout(layout->indexOf(ramp), fields({QStringLiteral("inputBlack"),
                            QStringLiteral("gamma"), QStringLiteral("inputWhite")}));
        layout->addLayout(fields({QStringLiteral("outputBlack"), QStringLiteral("outputWhite")}));
        for (auto* slider : {input, output}) {
            slider->setFocusPolicy(Qt::StrongFocus);
            slider->setAccessibleName(slider == input ? tr("Input Levels") : tr("Output Levels"));
            connect(slider, &TriangleSlider::dragEnded, this, &AdjustmentControls::gestureEnded);
        }
        insert(holder);
    } else {
        layout_->insertWidget(1, holder);
    }
    const auto slider = [this](const QString& key) {
        const QStringList prefixes{QString(), QStringLiteral("red."), QStringLiteral("green."), QStringLiteral("blue.")};
        return qobject_cast<QSlider*>(controlForTest(prefixes.value(groups_->currentIndex()) + key));
    };
    const auto update = [this, histogram, input, output, slider] {
        if (!groups_) return;
        auto* black = slider(QStringLiteral("inputBlack"));
        auto* white = slider(QStringLiteral("inputWhite"));
        auto* gamma = slider(QStringLiteral("gamma"));
        auto* outBlack = slider(QStringLiteral("outputBlack"));
        auto* outWhite = slider(QStringLiteral("outputWhite"));
        if (!black || !white || !gamma || !outBlack || !outWhite) return;
        const int lo = black->value();
        const int hi = white->value();
        input->setRange(0, 0, qMax(0, hi - 2));
        input->setRange(1, lo + 1, qMax(lo + 1, hi - 1));
        input->setRange(2, qMin(255, lo + 2), 255);
        input->setValue(0, lo);
        input->setValue(2, hi);
        input->setValue(1, lo + qRound(std::pow(0.5, gamma->value() / 100.0) * (hi - lo)));
        output->setValue(0, outBlack->value());
        output->setValue(1, outWhite->value());
        if (levelsHistogramSource_) histogram->setBins(levelsHistogramSource_(groups_->currentIndex()));
    };
    connect(groups_, &QComboBox::currentIndexChanged, holder, [this, update](int) { update(); emit levelsChannelChanged(); });
    for (const Row& row : rows_) {
        if (auto* value = qobject_cast<QSlider*>(row.control)) {
            connect(value, &QSlider::valueChanged, holder, [update](int) { update(); });
        }
    }
    connect(input, &TriangleSlider::valueChanged, holder, [slider](int index, int value) {
        auto* black = slider(QStringLiteral("inputBlack"));
        auto* white = slider(QStringLiteral("inputWhite"));
        auto* gamma = slider(QStringLiteral("gamma"));
        if (!black || !white || !gamma) return;
        if (index == 0) black->setValue(value);
        else if (index == 2) white->setValue(value);
        else {
            const double norm = std::clamp(double(value - black->value()) / qMax(1, white->value() - black->value()), 0.001, 0.999);
            gamma->setValue(qRound(100.0 * std::log(norm) / std::log(0.5)));
        }
    });
    connect(output, &TriangleSlider::valueChanged, holder, [slider](int index, int value) {
        if (auto* field = slider(index == 0 ? QStringLiteral("outputBlack") : QStringLiteral("outputWhite"))) field->setValue(value);
    });
    levelsRefresh_ = update;
    update();
}

void AdjustmentControls::setCurvesContext(const QString& mode, const CurveHistograms& histograms,
                                         ToolController* tools, CurvesControls::CanvasSample sample)
{
    curveMode_ = mode;
    curveHistograms_ = histograms;
    curveTools_ = tools;
    curveSample_ = std::move(sample);
    if (curves_) {
        curves_->setCanvas(curveTools_, curveSample_);
        curves_->setContext(curveMode_, curveHistograms_);
        curves_->reload();
    }
}

void AdjustmentControls::addCurves()
{
    curves_ = new CurvesControls(false, this);
    curves_->setAutoButton(curvesAutoButton_);
    curves_->setCurveSource(curveSource_);
    curves_->setContext(curveMode_, curveHistograms_);
    curves_->setCanvas(curveTools_, curveSample_);
    insert(curves_);
    connect(curves_, &CurvesControls::curveChanged, this, &AdjustmentControls::curveChanged);
    connect(curves_, &CurvesControls::grayPointPicked, this, &AdjustmentControls::grayPointPicked);
    connect(curves_, &CurvesControls::clippingPreviewChanged, this, &AdjustmentControls::curvesClippingChanged);
    connect(curves_, &CurvesControls::gestureStarted, this, &AdjustmentControls::curveGestureStarted);
    connect(curves_, &CurvesControls::gestureEnded, this, &AdjustmentControls::gestureEnded);
    auto* channels = curves_->findChild<QComboBox*>(QStringLiteral("adjustmentCurveChannel"));
    connect(channels, &QComboBox::currentIndexChanged, this, &AdjustmentControls::levelsChannelChanged);
    loadCurve();
}

void AdjustmentControls::setLevelsHistogramSource(std::function<std::array<int, 256>(int)> source)
{
    levelsHistogramSource_ = std::move(source);
}

void AdjustmentControls::focusFirstParameter()
{
    if (curves_) {
        curves_->graph()->selectFirstPoint();
        if (auto* field = findChild<QSpinBox*>(QStringLiteral("adjustmentCurveOutput"))) {
            field->setFocus(Qt::OtherFocusReason);
            field->selectAll();
            return;
        }
    }
    for (const Row& row : rows_) {
        if (!row.widget->isHidden()) {
            if (auto* field = row.widget->findChild<QDoubleSpinBox*>()) {
                field->setFocus(Qt::OtherFocusReason);
                field->selectAll();
                return;
            }
        }
    }
}

void AdjustmentControls::loadCurve()
{
    if (curves_) {
        curves_->reload();
    }
}

void AdjustmentControls::showGroup(int group)
{
    for (const Row& row : rows_) {
        row.widget->setVisible(row.group < 0 || row.group == group);
    }
    refreshReadouts();
}

bool AdjustmentControls::levelsClippingParameters(int& channel, int& black, int& white) const
{
    if (title_ == QLatin1String("Curves") && curves_) {
        if (!curves_->autoAvailable()) return false;
        const auto points = curves_->graph()->points();
        if (points.size() < 2) return false;
        channel = curves_->channel();
        black = qRound(points.first().x() * 255);
        white = qRound(points.last().x() * 255);
        return true;
    }
    if (title_ != QLatin1String("Levels") || !groups_) return false;
    const QStringList prefixes{QString(), QStringLiteral("red."), QStringLiteral("green."), QStringLiteral("blue.")};
    channel = groups_->currentIndex();
    auto* low = qobject_cast<QSlider*>(controlForTest(prefixes.value(channel) + QStringLiteral("inputBlack")));
    auto* high = qobject_cast<QSlider*>(controlForTest(prefixes.value(channel) + QStringLiteral("inputWhite")));
    if (!low || !high) return false;
    black = low->value();
    white = high->value();
    return true;
}

bool AdjustmentControls::dragging() const
{
    const auto sliders = findChildren<QSlider*>();
    const auto triangles = findChildren<TriangleSlider*>();
    return std::any_of(sliders.cbegin(), sliders.cend(),
                       [](const QSlider* slider) { return slider->isSliderDown(); })
        || std::any_of(triangles.cbegin(), triangles.cend(),
                       [](const TriangleSlider* slider) { return slider->isDragging(); });
}

QWidget* AdjustmentControls::controlForTest(const QString& key) const
{
    for (const Row& row : rows_) {
        if (row.key == key) {
            return row.control;
        }
    }
    if (curves_) {
        return key == QLatin1String("curve") ? curves_->graph() : curves_->findChild<QWidget*>(key);
    }
    if (key == QLatin1String("group")) {
        return groups_;
    }
    return nullptr;
}

} // namespace pictura

#include "moc_adjustment_controls.cpp"
