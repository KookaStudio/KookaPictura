#include "brush_panel.h"

#include "bristle_preview.h"

#include "numeric_field.h"

#include "paint_tip.h"
#include "preset_store.h"
#include "theme.h"
#include "tools.h"

#include <QtCore/QEvent>
#include <QtCore/QSignalBlocker>
#include <QtCore/QStringList>
#include <QtGui/QImage>
#include <QtGui/QPainter>
#include <QtGui/QPixmap>
#include <QtGui/QRadialGradient>
#include <QtWidgets/QApplication>
#include <QtWidgets/QCheckBox>
#include <QtWidgets/QComboBox>
#include <QtWidgets/QFrame>
#include <QtWidgets/QGridLayout>
#include <QtWidgets/QHBoxLayout>
#include <QtWidgets/QLabel>
#include <QtWidgets/QListWidget>
#include <QtWidgets/QPushButton>
#include <QtWidgets/QToolButton>
#include <QtWidgets/QScrollArea>
#include <QtWidgets/QSpinBox>
#include <QtWidgets/QStackedWidget>
#include <QtWidgets/QStyle>
#include <QtWidgets/QVBoxLayout>

#include <algorithm>
#include <array>
#include <cstdint>

namespace pictura {

// The tip-shape indicator: the tip's ellipse at its angle and roundness.
class TipShapeView : public QWidget {
public:
    explicit TipShapeView(QWidget* parent)
        : QWidget(parent)
    {
        setAccessibleName(tr("Brush tip"));
        setFixedSize(72, 72);
    }

    void setShape(int angle, int roundness)
    {
        angle_ = angle;
        roundness_ = roundness;
        setAccessibleDescription(tr("Angle %1 degrees, roundness %2%").arg(angle).arg(roundness));
        update();
    }

protected:
    void paintEvent(QPaintEvent*) override
    {
        QPainter p(this);
        p.setRenderHint(QPainter::Antialiasing, true);
        p.fillRect(rect(), palette().base());
        p.translate(width() / 2.0, height() / 2.0);
        const double r = width() / 2.0 - 6.0;
        p.setPen(QPen(palette().text().color(), 1.0));
        p.drawLine(QPointF(-r, 0), QPointF(r, 0));
        p.rotate(-angle_);
        p.setPen(QPen(palette().highlight().color(), 1.5));
        p.drawEllipse(QPointF(), r, r * roundness_ / 100.0);
        p.drawLine(QPointF(0, 0), QPointF(r, 0));
    }

private:
    int angle_ = 0;
    int roundness_ = 100;
};

namespace {

// A small padlock drawn into the set row: closed when the set is locked.
QIcon padlockIcon(bool locked)
{
    QPixmap pm(12, 12);
    pm.fill(Qt::transparent);
    QPainter p(&pm);
    p.setRenderHint(QPainter::Antialiasing, true);
    const QPalette palette = QApplication::palette();
    p.setPen(QPen(palette.color(QPalette::Text), 1.2));
    if (locked) {
        p.drawArc(QRectF(3, 1, 6, 6), 0, 180 * 16);
    } else {
        p.drawArc(QRectF(4, 1, 6, 6), 0, 180 * 16);
    }
    p.setBrush(palette.color(QPalette::ButtonText));
    p.drawRoundedRect(QRectF(2.5, 5.5, 7, 5.5), 1.0, 1.0);
    return QIcon(pm);
}

QColor tipInk(const QWidget& widget)
{
    QColor ink = Theme::tokenColor(QStringLiteral("icon"));
    if (!ink.isValid()) {
        ink = widget.palette().color(QPalette::WindowText);
    }
    return ink;
}

struct StandardTip {
    int size;
    int hardness;
};

// Hard and soft round tips in the spirit of CS6's default set.
constexpr std::array<StandardTip, 18> kStandardTips = {{
    {1, 100}, {3, 100}, {5, 100}, {9, 100}, {13, 100}, {19, 100},
    {5, 0}, {9, 0}, {13, 0}, {17, 0}, {21, 0}, {27, 0},
    {35, 0}, {45, 0}, {65, 0}, {100, 0}, {200, 0}, {300, 0},
}};

QIcon tipIcon(const StandardTip& tip, const QColor& ink)
{
    QPixmap pm(24, 24);
    pm.fill(Qt::transparent);
    QPainter p(&pm);
    p.setRenderHint(QPainter::Antialiasing, true);
    const double r = 2.0 + 6.0 * std::min(tip.size, 60) / 60.0;
    QColor fade = ink;
    fade.setAlpha(0);
    QRadialGradient g(QPointF(12, 9), r);
    g.setColorAt(0.0, ink);
    g.setColorAt(tip.hardness / 100.0 * 0.95, ink);
    g.setColorAt(1.0, fade);
    p.setPen(Qt::NoPen);
    p.setBrush(g);
    p.drawEllipse(QPointF(12, 9), r, r);
    p.setPen(ink);
    QFont font = p.font();
    font.setPixelSize(8);
    p.setFont(font);
    p.drawText(QRect(0, 17, 24, 7), Qt::AlignCenter, QString::number(tip.size));
    return QIcon(pm);
}

NumericFieldConfig field(double lo, double hi, const QString& suffix, const QString& name)
{
    NumericFieldConfig config;
    config.minimum = lo;
    config.maximum = hi;
    config.suffix = suffix;
    config.popup = true;
    config.objectName = name;
    return config;
}

// CS6's Brush panel option sets past Brush Tip Shape, in panel order.
constexpr const char* kDynamics[] = {
    "Shape Dynamics", "Scattering", "Texture",     "Dual Brush",  "Color Dynamics",
    "Transfer",       "Brush Pose", "Noise",       "Wet Edges",   "Build-up",
    "Smoothing",      "Protect Texture",
};

// The option sets with a page of their own, an enable checkbox, and a padlock.
bool isLockableSet(const QString& name)
{
    static const QStringList sets = {
        QStringLiteral("Shape Dynamics"), QStringLiteral("Scattering"),
        QStringLiteral("Texture"),        QStringLiteral("Dual Brush"),
        QStringLiteral("Color Dynamics"), QStringLiteral("Transfer"),
        QStringLiteral("Brush Pose"),
    };
    return sets.contains(name);
}

// Each set row's enable flag, or `nullptr` for a toggle that lives on the
// paint options instead (Noise, Wet Edges, Smoothing).
bool BrushDynamics::* setFlag(const QString& name)
{
    if (name == QLatin1String("Shape Dynamics")) return &BrushDynamics::shapeEnabled;
    if (name == QLatin1String("Scattering")) return &BrushDynamics::scatterEnabled;
    if (name == QLatin1String("Texture")) return &BrushDynamics::textureEnabled;
    if (name == QLatin1String("Dual Brush")) return &BrushDynamics::dualEnabled;
    if (name == QLatin1String("Color Dynamics")) return &BrushDynamics::colorEnabled;
    if (name == QLatin1String("Transfer")) return &BrushDynamics::transferEnabled;
    if (name == QLatin1String("Brush Pose")) return &BrushDynamics::poseEnabled;
    if (name == QLatin1String("Protect Texture")) return &BrushDynamics::protectTexture;
    return nullptr;
}

bool BrushDynamics::* setLock(const QString& name)
{
    if (name == QLatin1String("Shape Dynamics")) return &BrushDynamics::lockShape;
    if (name == QLatin1String("Scattering")) return &BrushDynamics::lockScatter;
    if (name == QLatin1String("Texture")) return &BrushDynamics::lockTexture;
    if (name == QLatin1String("Dual Brush")) return &BrushDynamics::lockDual;
    if (name == QLatin1String("Color Dynamics")) return &BrushDynamics::lockColor;
    if (name == QLatin1String("Transfer")) return &BrushDynamics::lockTransfer;
    if (name == QLatin1String("Brush Pose")) return &BrushDynamics::lockPose;
    return nullptr;
}

// The standalone toggles stored on the paint options.
bool paintToggle(const PaintOptions& paint, const QString& name)
{
    if (name == QLatin1String("Noise")) return paint.noise();
    if (name == QLatin1String("Wet Edges")) return paint.wetEdges();
    return paint.smoothing();
}

void setPaintToggle(PaintOptions& paint, const QString& name, bool on)
{
    if (name == QLatin1String("Noise")) {
        paint.setNoise(on);
    } else if (name == QLatin1String("Wet Edges")) {
        paint.setWetEdges(on);
    } else {
        paint.setSmoothing(on);
    }
}

QString standardTipName(const StandardTip& tip)
{
    return tip.hardness == 100 ? QObject::tr("Hard Round %1").arg(tip.size)
                               : QObject::tr("Soft Round %1").arg(tip.size);
}

// The Dual Brush tip list's item roles: a round tip's kStandardTips index (-1
// for a sampled tip), and a sampled tip's library bytes, name, and size.
constexpr int kDualRoundRole = Qt::UserRole;
constexpr int kDualNativeRole = Qt::UserRole + 1;
constexpr int kDualNameRole = Qt::UserRole + 2;
constexpr int kDualSizeRole = Qt::UserRole + 3;

bool isSampledBrushRow(const PresetRow& row)
{
    return !row.native.isEmpty() && row.values.value(QStringLiteral("index")).toInt(-1) < 0
        && !row.values.contains(QStringLiteral("bristle"));
}

// Fill the Dual Brush tip list with the round tips and the library's sampled
// tips, keeping a chosen sampled tip that has left the library, and select
// the brush's tip. The list is rebuilt only when its entries change, so a
// selection made from the list does not clear it under its own signal.
void fillDualTips(QComboBox& tips, const BrushDynamics& d)
{
    struct Entry {
        QString text;
        int round;
        QByteArray native;
        int size;
    };
    std::vector<Entry> entries;
    for (size_t i = 0; i < kStandardTips.size(); ++i) {
        entries.push_back({standardTipName(kStandardTips[i]), int(i), {}, 0});
    }
    bool listed = d.dualTip.isEmpty();
    for (const PresetRow& row : PresetStore::current().rows(PresetType::Brushes)) {
        if (isSampledBrushRow(row)) {
            listed = listed || row.native == d.dualTip;
            entries.push_back({row.name, -1, row.native,
                               qRound(row.values.value(QStringLiteral("size")).toDouble())});
        }
    }
    if (!listed) {
        const QString name = d.dualTipName.isEmpty() ? QObject::tr("Sampled Tip") : d.dualTipName;
        entries.push_back({name, -1, d.dualTip, 0});
    }
    const QSignalBlocker block(&tips);
    bool same = tips.count() == int(entries.size());
    for (int i = 0; same && i < tips.count(); ++i) {
        same = tips.itemText(i) == entries[size_t(i)].text
            && tips.itemData(i, kDualNativeRole).toByteArray() == entries[size_t(i)].native;
    }
    if (!same) {
        tips.clear();
        for (const Entry& e : entries) {
            tips.addItem(e.text);
            const int at = tips.count() - 1;
            tips.setItemData(at, e.round, kDualRoundRole);
            tips.setItemData(at, e.native, kDualNativeRole);
            tips.setItemData(at, e.text, kDualNameRole);
            tips.setItemData(at, e.size, kDualSizeRole);
        }
    }
    int match = -1;
    for (int i = 0; i < int(entries.size()); ++i) {
        const Entry& e = entries[size_t(i)];
        if (d.dualTip.isEmpty() ? e.round >= 0 && kStandardTips[size_t(e.round)].size == d.dualSize
                                      && kStandardTips[size_t(e.round)].hardness == d.dualHardness
                                : e.native == d.dualTip) {
            match = i;
        }
    }
    tips.setCurrentIndex(match);
}

} // namespace

BrushPanel::BrushPanel(QWidget* parent)
    : QWidget(parent)
{
    // The content scrolls, so the panel's size never widens or lengthens the
    // column and groups it shares.
    auto* outer = new QVBoxLayout(this);
    outer->setContentsMargins(0, 0, 0, 0);
    auto* scroll = new QScrollArea(this);
    scroll->setWidgetResizable(true);
    scroll->setFrameShape(QFrame::NoFrame);
    auto* content = new QWidget(scroll);
    scroll->setWidget(content);
    outer->addWidget(scroll);
    auto* layout = new QVBoxLayout(content);
    presetsButton_ = new QPushButton(tr("Brush Presets"), this);
    presetsButton_->setObjectName(QStringLiteral("brushPresetsButton"));
    presetsButton_->setToolTip(tr("Open the Brush Preset picker"));
    connect(presetsButton_, &QPushButton::clicked, this, &BrushPanel::brushPresetsRequested);

    auto* body = new QHBoxLayout();
    body->setObjectName(QStringLiteral("brushPanelBody"));
    sets_ = new QListWidget(this);
    sets_->setObjectName(QStringLiteral("brushOptionSets"));
    // Narrow enough that the docked panel never widens the column it shares.
    sets_->setMaximumWidth(110);
    auto* tipShape = new QListWidgetItem(tr("Brush Tip Shape"), sets_);
    tipShape->setData(Qt::UserRole, QStringLiteral("tip"));
    sets_->setCurrentItem(tipShape);
    for (const char* name : kDynamics) {
        const QString label = QString::fromLatin1(name);
        auto* item = new QListWidgetItem(label, sets_);
        item->setData(Qt::UserRole, label);
        if (label == QLatin1String("Build-up")) {
            // The standalone Airbrush/Build-up toggle: the options-bar Airbrush
            // button is the other view of this one flag.
            buildUp_ = item;
            item->setFlags(Qt::ItemIsEnabled | Qt::ItemIsSelectable | Qt::ItemIsUserCheckable);
            item->setToolTip(tr("Build up paint while the mouse button is held "
                                "(the options-bar Airbrush option)"));
        } else {
            item->setFlags(Qt::ItemIsEnabled | Qt::ItemIsSelectable | Qt::ItemIsUserCheckable);
            item->setCheckState(Qt::Unchecked);
            item->setToolTip(isLockableSet(label)
                                 ? tr("%1: turn the set on or off").arg(label)
                                 : tr("%1: turn the option on or off").arg(label));
        }
    }
    connect(sets_, &QListWidget::itemChanged, this, [this](QListWidgetItem* item) {
        if (!paint_) {
            return;
        }
        if (item == buildUp_) {
            paint_->setAirbrush(item->checkState() == Qt::Checked);
            return;
        }
        const QString name = item->data(Qt::UserRole).toString();
        const bool on = item->checkState() == Qt::Checked;
        if (name == QLatin1String("tip")) {
            return;
        }
        if (bool BrushDynamics::* flag = setFlag(name)) {
            BrushDynamics d = paint_->dynamics();
            d.*flag = on;
            paint_->setDynamics(d);
        } else {
            setPaintToggle(*paint_, name, on);
        }
        refreshDynamics();
    });
    connect(sets_, &QListWidget::currentItemChanged, this,
            [this](QListWidgetItem* current, QListWidgetItem*) {
                if (!pages_ || !current) {
                    return;
                }
                // One page per row, in row order.
                pages_->setCurrentIndex(sets_->row(current));
                refreshDynamics();
            });
    // Clicking the already-current row still shows its page: a row can keep
    // the current flag while the stack was left on another page.
    connect(sets_, &QListWidget::itemClicked, this, [this](QListWidgetItem* item) {
        if (pages_ && item) {
            pages_->setCurrentIndex(sets_->row(item));
            refreshDynamics();
        }
    });

    auto* page = new QWidget(this);
    auto* pageLayout = new QVBoxLayout(page);
    auto* grid = new QGridLayout();
    grid->setSpacing(2);
    for (size_t i = 0; i < kStandardTips.size(); ++i) {
        const StandardTip tip = kStandardTips[i];
        auto* button = new QToolButton(page);
        button->setObjectName(QStringLiteral("brushTip%1").arg(i));
        button->setIcon(tipIcon(tip, Theme::tokenColor(QStringLiteral("icon"))));
        button->setIconSize(QSize(24, 24));
        tipButtons_.push_back(button);
        button->setAutoRaise(true);
        button->setToolTip(standardTipName(tip));
        grid->addWidget(button, int(i) / 6, int(i) % 6);
        connect(button, &QToolButton::clicked, this, [this, tip] {
            if (paint_) {
                paint_->setSampledPreset({});
                auto media = paint_->media();
                media.kind = 0;
                paint_->setMedia(media);
                paint_->setBristleEnabled(false);
                paint_->setSize(tip.size);
                paint_->setHardness(tip.hardness);
                paint_->setRoundness(100);
                paint_->setTipAngle(0);
            }
        });
    }
    pageLayout->addLayout(grid);

    size_ = new NumericField(tr("Size"), field(1, 5000, tr(" px"), QStringLiteral("brushPanelSize")),
                             page);
    pageLayout->addWidget(size_);

    auto* shapeRow = new QHBoxLayout();
    auto* shapeFields = new QVBoxLayout();
    auto* flips = new QVBoxLayout();
    flipX_ = new QCheckBox(tr("Flip X"), page);
    flipX_->setObjectName(QStringLiteral("brushPanelFlipX"));
    flipY_ = new QCheckBox(tr("Flip Y"), page);
    flipY_->setObjectName(QStringLiteral("brushPanelFlipY"));
    flips->addWidget(flipX_);
    flips->addWidget(flipY_);
    shapeFields->addLayout(flips);
    angle_ = new NumericField(tr("Angle:"),
                              field(-180, 180, QStringLiteral("°"), QStringLiteral("brushPanelAngle")),
                              page);
    roundness_ = new NumericField(
        tr("Roundness:"), field(1, 100, QStringLiteral("%"), QStringLiteral("brushPanelRoundness")),
        page);
    shapeFields->addWidget(angle_);
    shapeFields->addWidget(roundness_);
    shapeRow->addLayout(shapeFields);
    shape_ = new TipShapeView(page);
    shapeRow->addWidget(shape_);
    pageLayout->addLayout(shapeRow);

    hardness_ = new NumericField(
        tr("Hardness"), field(0, 100, QStringLiteral("%"), QStringLiteral("brushPanelHardness")),
        page);
    pageLayout->addWidget(hardness_);
    buildMediaTips(page, pageLayout);

    auto* bristleLine = new QFrame(page);
    bristleLine->setFrameShape(QFrame::HLine);
    bristleLine->setFrameShadow(QFrame::Sunken);
    pageLayout->addWidget(bristleLine);
    bristleEnabled_ = new QCheckBox(tr("Bristle Tip"), page);
    bristleEnabled_->setObjectName(QStringLiteral("brushBristleEnabled"));
    bristleEnabled_->setToolTip(tr("Draw the dab as a bundle of individual bristle tracks"));
    pageLayout->addWidget(bristleEnabled_);

    auto* bristleShapeRow = new QHBoxLayout();
    bristleShapeRow->addWidget(new QLabel(tr("Shape:"), page));
    bristleShape_ = new QComboBox(page);
    bristleShape_->setObjectName(QStringLiteral("brushBristleShape"));
    // Photoshop's order; the item data is the stored shape index.
    const std::pair<QString, int> shapes[] = {
        {tr("Round Point"), 0}, {tr("Round Blunt"), 6}, {tr("Round Curve"), 2},
        {tr("Round Angle"), 7}, {tr("Round Fan"), 1},   {tr("Flat Point"), 8},
        {tr("Flat Blunt"), 3},  {tr("Flat Curve"), 5},  {tr("Flat Angle"), 9},
        {tr("Flat Fan"), 4}};
    for (const auto& [name, index] : shapes) {
        bristleShape_->addItem(name, index);
    }
    bristleShapeRow->addWidget(bristleShape_, 1);
    pageLayout->addLayout(bristleShapeRow);

    bristleDensity_ = new NumericField(
        tr("Bristles"), field(0, 100, QStringLiteral("%"), QStringLiteral("brushBristleDensity")),
        page);
    pageLayout->addWidget(bristleDensity_);
    bristleLength_ = new NumericField(
        tr("Length"), field(0, PaintOptions::kMaxBristleLength, QStringLiteral("%"),
                            QStringLiteral("brushBristleLength")),
        page);
    pageLayout->addWidget(bristleLength_);
    bristleThickness_ = new NumericField(
        tr("Thickness"),
        field(0, PaintOptions::kMaxBristleThickness, QStringLiteral("%"),
              QStringLiteral("brushBristleThickness")), page);
    pageLayout->addWidget(bristleThickness_);
    bristleStiffness_ = new NumericField(
        tr("Stiffness"),
        field(0, 100, QStringLiteral("%"), QStringLiteral("brushBristleStiffness")), page);
    pageLayout->addWidget(bristleStiffness_);
    bristlePreview_ = new BristlePreview(page);
    bristlePreview_->hide();
    pageLayout->addWidget(bristlePreview_);

    auto* spacingRow = new QHBoxLayout();
    auto* spacingOn = new QCheckBox(tr("Spacing"), page);
    spacingOn->setObjectName(QStringLiteral("brushPanelSpacingOn"));
    spacingOn->setChecked(true);
    spacingOn->setEnabled(false);
    spacingOn->setToolTip(tr("Spacing off (spacing by drag speed): not implemented yet"));
    spacing_ = new NumericField(QString(),
                                field(1, 1000, QStringLiteral("%"), QStringLiteral("brushPanelSpacing")),
                                page);
    spacingRow->addWidget(spacingOn);
    spacingRow->addWidget(spacing_, 1);
    pageLayout->addLayout(spacingRow);
    pageLayout->addStretch(1);

    pages_ = new QStackedWidget(this);
    pages_->setObjectName(QStringLiteral("brushDynamicsPages"));
    pages_->addWidget(page);
    buildDynamicsPages();

    lockButton_ = new QToolButton(this);
    lockButton_->setObjectName(QStringLiteral("brushSetLock"));
    lockButton_->setCheckable(true);
    lockButton_->setText(tr("Lock"));
    lockButton_->setToolTip(tr("Keep this set's values when a brush preset is chosen"));
    connect(lockButton_, &QToolButton::clicked, this,
            [this](bool checked) { setSelectedSetLock(checked); });
    auto* setColumn = new QVBoxLayout();
    setColumn->addWidget(sets_);
    setColumn->addWidget(lockButton_, 0, Qt::AlignLeft);
    body->addLayout(setColumn);
    body->addWidget(pages_, 1);

    preview_ = new QLabel(this);
    preview_->setObjectName(QStringLiteral("brushPanelPreview"));
    preview_->setFixedHeight(72);
    // The rendered pixmap must not set the label's minimum width.
    preview_->setSizePolicy(QSizePolicy::Ignored, QSizePolicy::Fixed);
    preview_->setAlignment(Qt::AlignCenter);
    preview_->setObjectName(QStringLiteral("brushTipPreview"));

    layout->addWidget(presetsButton_, 0, Qt::AlignLeft);
    layout->addLayout(body, 1);
    layout->addWidget(preview_);

    connect(size_, &NumericField::valueChanged, this, [this](double v) {
        if (paint_) {
            paint_->setSize(qRound(v));
        }
    });
    connect(hardness_, &NumericField::valueChanged, this, [this](double v) {
        if (paint_) {
            paint_->setHardness(qRound(v));
        }
    });
    connect(bristleEnabled_, &QCheckBox::toggled, this, [this](bool on) {
        if (paint_) {
            paint_->setBristleEnabled(on);
        }
    });
    connect(bristleShape_, QOverload<int>::of(&QComboBox::currentIndexChanged), this,
            [this](int index) {
                if (paint_) {
                    paint_->setBristleShape(bristleShape_->itemData(index).toInt());
                }
            });
    connect(bristleDensity_, &NumericField::valueChanged, this, [this](double v) {
        if (paint_) {
            paint_->setBristleDensity(qRound(v));
        }
    });
    connect(bristleLength_, &NumericField::valueChanged, this, [this](double v) {
        if (paint_) {
            paint_->setBristleLength(qRound(v));
        }
    });
    connect(bristleThickness_, &NumericField::valueChanged, this, [this](double v) {
        if (paint_) {
            paint_->setBristleThickness(qRound(v));
        }
    });
    connect(bristleStiffness_, &NumericField::valueChanged, this, [this](double v) {
        if (paint_) {
            paint_->setBristleStiffness(qRound(v));
        }
    });
    connect(angle_, &NumericField::valueChanged, this, [this](double v) {
        if (paint_) {
            paint_->setTipAngle(qRound(v));
        }
    });
    connect(roundness_, &NumericField::valueChanged, this, [this](double v) {
        if (paint_) {
            paint_->setRoundness(qRound(v));
        }
    });
    connect(spacing_, &NumericField::valueChanged, this, [this](double v) {
        if (paint_) {
            paint_->setSpacing(qRound(v));
        }
    });
    auto flip = [this](bool) {
        if (paint_) {
            paint_->setFlip(flipX_->isChecked(), flipY_->isChecked());
        }
    };
    connect(flipX_, &QCheckBox::toggled, this, flip);
    connect(flipY_, &QCheckBox::toggled, this, flip);
}

void BrushPanel::buildDynamicsPages()
{
    auto addInt = [this](QBoxLayout* layout, const QString& key, const QString& label,
                         int lo, int hi, const QString& suffix,
                         int BrushDynamics::* member) {
        auto* f = new NumericField(label, field(lo, hi, suffix, key), this);
        f->setObjectName(key);
        layout->addWidget(f);
        dynWidgets_.insert(key, f);
        connect(f, &NumericField::valueChanged, this, [this, member](double v) {
            updateDynamics([member, v](BrushDynamics& d) { d.*member = qRound(v); });
        });
        dynRefreshers_.push_back([f, member](const BrushDynamics& d) {
            const QSignalBlocker block(f);
            f->setValue(d.*member);
        });
    };
    auto addBool = [this](QBoxLayout* layout, const QString& key, const QString& label,
                          bool BrushDynamics::* member) {
        auto* c = new QCheckBox(label, this);
        c->setObjectName(key);
        layout->addWidget(c);
        dynWidgets_.insert(key, c);
        connect(c, &QCheckBox::toggled, this, [this, member](bool on) {
            updateDynamics([member, on](BrushDynamics& d) { d.*member = on; });
        });
        dynRefreshers_.push_back([c, member](const BrushDynamics& d) {
            const QSignalBlocker block(c);
            c->setChecked(d.*member);
        });
    };
    auto addControl = [this](QBoxLayout* layout, const QString& key, const QString& label,
                             int BrushDynamics::* control, int BrushDynamics::* fade) {
        auto* row = new QHBoxLayout();
        row->addWidget(new QLabel(label, this));
        auto* combo = new QComboBox(this);
        combo->setObjectName(key + QStringLiteral("Control"));
        combo->addItems({tr("Off"), tr("Fade"), tr("Pen Pressure"), tr("Pen Tilt"),
                         tr("Stylus Wheel"), tr("Rotation"), tr("Initial Direction"),
                         tr("Direction")});
        auto* spin = new QSpinBox(this);
        spin->setObjectName(key + QStringLiteral("Fade"));
        spin->setRange(1, 9999);
        spin->setSuffix(tr(" steps"));
        spin->setVisible(false);
        row->addWidget(combo);
        row->addWidget(spin);
        layout->addLayout(row);
        dynWidgets_.insert(combo->objectName(), combo);
        dynWidgets_.insert(spin->objectName(), spin);
        connect(combo, QOverload<int>::of(&QComboBox::currentIndexChanged), this,
                [this, control, spin](int index) {
                    spin->setVisible(index == 1);
                    updateDynamics([control, index](BrushDynamics& d) { d.*control = index; });
                });
        connect(spin, QOverload<int>::of(&QSpinBox::valueChanged), this,
                [this, fade](int value) {
                    updateDynamics([fade, value](BrushDynamics& d) { d.*fade = value; });
                });
        dynRefreshers_.push_back([combo, spin, control, fade](const BrushDynamics& d) {
            const QSignalBlocker blockCombo(combo);
            const QSignalBlocker blockSpin(spin);
            combo->setCurrentIndex(d.*control);
            spin->setValue(d.*fade);
            spin->setVisible(d.*control == 1);
        });
    };

    auto addCombo = [this](QBoxLayout* layout, const QString& key, const QString& label,
                           const QStringList& items, int BrushDynamics::* member) {
        auto* row = new QHBoxLayout();
        row->addWidget(new QLabel(label, this));
        auto* combo = new QComboBox(this);
        combo->setObjectName(key);
        combo->addItems(items);
        row->addWidget(combo, 1);
        layout->addLayout(row);
        dynWidgets_.insert(key, combo);
        connect(combo, QOverload<int>::of(&QComboBox::currentIndexChanged), this,
                [this, member](int index) {
                    if (index >= 0) {
                        updateDynamics([member, index](BrushDynamics& d) { d.*member = index; });
                    }
                });
        dynRefreshers_.push_back([combo, member](const BrushDynamics& d) {
            const QSignalBlocker block(combo);
            combo->setCurrentIndex(d.*member);
        });
    };

    for (const char* name : kDynamics) {
        const QString label = QString::fromLatin1(name);
        auto* page = new QWidget(this);
        auto* layout = new QVBoxLayout(page);
        if (label == QLatin1String("Shape Dynamics")) {
            addInt(layout, QStringLiteral("dynShapeSizeJitter"), tr("Size Jitter"), 0, 100,
                   QStringLiteral("%"), &BrushDynamics::sizeJitter);
            addInt(layout, QStringLiteral("dynShapeMinDiameter"), tr("Minimum Diameter"), 0, 100,
                   QStringLiteral("%"), &BrushDynamics::minDiameter);
            addControl(layout, QStringLiteral("dynShapeSize"), tr("Size Control"),
                       &BrushDynamics::sizeControl, &BrushDynamics::sizeFade);
            addInt(layout, QStringLiteral("dynShapeAngleJitter"), tr("Angle Jitter"), 0, 180,
                   QStringLiteral("°"), &BrushDynamics::angleJitter);
            addControl(layout, QStringLiteral("dynShapeAngle"), tr("Angle Control"),
                       &BrushDynamics::angleControl, &BrushDynamics::angleFade);
            addInt(layout, QStringLiteral("dynShapeRoundnessJitter"), tr("Roundness Jitter"), 0,
                   100, QStringLiteral("%"), &BrushDynamics::roundnessJitter);
            addInt(layout, QStringLiteral("dynShapeMinRoundness"), tr("Minimum Roundness"), 0, 100,
                   QStringLiteral("%"), &BrushDynamics::minRoundness);
            addControl(layout, QStringLiteral("dynShapeRoundness"), tr("Roundness Control"),
                       &BrushDynamics::roundnessControl, &BrushDynamics::roundnessFade);
            addInt(layout, QStringLiteral("dynShapeTiltScale"), tr("Tilt Scale"), 0, 100,
                   QStringLiteral("%"), &BrushDynamics::tiltScale);
            addBool(layout, QStringLiteral("dynShapeProjection"), tr("Brush Projection"),
                    &BrushDynamics::brushProjection);
        } else if (label == QLatin1String("Scattering")) {
            addInt(layout, QStringLiteral("dynScatterAmount"), tr("Scatter"), 0, 1000,
                   QStringLiteral("%"), &BrushDynamics::scatter);
            addControl(layout, QStringLiteral("dynScatter"), tr("Scatter Control"),
                       &BrushDynamics::scatterControl, &BrushDynamics::scatterFade);
            addBool(layout, QStringLiteral("dynScatterBothAxes"), tr("Both Axes"),
                    &BrushDynamics::bothAxes);
            addInt(layout, QStringLiteral("dynScatterCount"), tr("Count"), 1, 16, QString(),
                   &BrushDynamics::count);
            addInt(layout, QStringLiteral("dynScatterCountJitter"), tr("Count Jitter"), 0, 100,
                   QStringLiteral("%"), &BrushDynamics::countJitter);
            addControl(layout, QStringLiteral("dynScatterCount"), tr("Count Control"),
                       &BrushDynamics::countControl, &BrushDynamics::countFade);
        } else if (label == QLatin1String("Color Dynamics")) {
            addBool(layout, QStringLiteral("dynColorApplyPerTip"), tr("Apply Per Tip"),
                    &BrushDynamics::applyPerTip);
            addInt(layout, QStringLiteral("dynColorFgBgJitter"),
                   tr("Foreground/Background Jitter"), 0, 100, QStringLiteral("%"),
                   &BrushDynamics::fgBgJitter);
            addControl(layout, QStringLiteral("dynColorFgBg"), tr("FG/BG Control"),
                       &BrushDynamics::fgBgControl, &BrushDynamics::fgBgFade);
            addInt(layout, QStringLiteral("dynColorHueJitter"), tr("Hue Jitter"), 0, 100,
                   QStringLiteral("%"), &BrushDynamics::hueJitter);
            addInt(layout, QStringLiteral("dynColorSaturationJitter"), tr("Saturation Jitter"),
                   0, 100, QStringLiteral("%"), &BrushDynamics::saturationJitter);
            addInt(layout, QStringLiteral("dynColorBrightnessJitter"), tr("Brightness Jitter"),
                   0, 100, QStringLiteral("%"), &BrushDynamics::brightnessJitter);
            addInt(layout, QStringLiteral("dynColorPurity"), tr("Purity"), -100, 100,
                   QStringLiteral("%"), &BrushDynamics::purity);
        } else if (label == QLatin1String("Transfer")) {
            addInt(layout, QStringLiteral("dynTransferOpacityJitter"), tr("Opacity Jitter"), 0,
                   100, QStringLiteral("%"), &BrushDynamics::opacityJitter);
            addControl(layout, QStringLiteral("dynTransferOpacity"), tr("Opacity Control"),
                       &BrushDynamics::opacityControl, &BrushDynamics::opacityFade);
            addInt(layout, QStringLiteral("dynTransferFlowJitter"), tr("Flow Jitter"), 0, 100,
                   QStringLiteral("%"), &BrushDynamics::flowJitter);
            addControl(layout, QStringLiteral("dynTransferFlow"), tr("Flow Control"),
                       &BrushDynamics::flowControl, &BrushDynamics::flowFade);
        } else if (label == QLatin1String("Brush Pose")) {
            addInt(layout, QStringLiteral("dynPoseTiltX"), tr("Tilt X"), -90, 90,
                   QStringLiteral("°"), &BrushDynamics::poseTiltX);
            addBool(layout, QStringLiteral("dynPoseOverrideTiltX"), tr("Tilt X Override"),
                    &BrushDynamics::overrideTiltX);
            addInt(layout, QStringLiteral("dynPoseTiltY"), tr("Tilt Y"), -90, 90,
                   QStringLiteral("°"), &BrushDynamics::poseTiltY);
            addBool(layout, QStringLiteral("dynPoseOverrideTiltY"), tr("Tilt Y Override"),
                    &BrushDynamics::overrideTiltY);
            addInt(layout, QStringLiteral("dynPoseRotation"), tr("Rotation"), 0, 360,
                   QStringLiteral("°"), &BrushDynamics::poseRotation);
            addBool(layout, QStringLiteral("dynPoseOverrideRotation"), tr("Rotation Override"),
                    &BrushDynamics::overrideRotation);
            addInt(layout, QStringLiteral("dynPosePressure"), tr("Pressure"), 0, 100,
                   QStringLiteral("%"), &BrushDynamics::posePressure);
            addBool(layout, QStringLiteral("dynPoseOverridePressure"), tr("Pressure Override"),
                    &BrushDynamics::overridePressure);
        } else if (label == QLatin1String("Texture")) {
            QStringList patterns;
            for (int i = 0; i < stamp_pattern_count(); ++i) {
                patterns << QString(stamp_pattern_name(i));
            }
            addCombo(layout, QStringLiteral("dynTexturePattern"), tr("Pattern"), patterns,
                     &BrushDynamics::texturePattern);
            addBool(layout, QStringLiteral("dynTextureInvert"), tr("Invert"),
                    &BrushDynamics::textureInvert);
            addInt(layout, QStringLiteral("dynTextureScale"), tr("Scale"), 1, 1000,
                   QStringLiteral("%"), &BrushDynamics::textureScale);
            addInt(layout, QStringLiteral("dynTextureBrightness"), tr("Brightness"), -150, 150,
                   QString(), &BrushDynamics::textureBrightness);
            addInt(layout, QStringLiteral("dynTextureContrast"), tr("Contrast"), -150, 150,
                   QString(), &BrushDynamics::textureContrast);
            addBool(layout, QStringLiteral("dynTextureEachTip"), tr("Texture Each Tip"),
                    &BrushDynamics::textureEachTip);
            addCombo(layout, QStringLiteral("dynTextureMode"), tr("Mode"),
                     {tr("Multiply"), tr("Subtract"), tr("Darken"), tr("Overlay"),
                      tr("Color Dodge"), tr("Color Burn"), tr("Linear Burn"), tr("Hard Mix"),
                      tr("Linear Height"), tr("Height")},
                     &BrushDynamics::textureMode);
            addInt(layout, QStringLiteral("dynTextureDepth"), tr("Depth"), 0, 100,
                   QStringLiteral("%"), &BrushDynamics::textureDepth);
            addInt(layout, QStringLiteral("dynTextureMinDepth"), tr("Minimum Depth"), 0, 100,
                   QStringLiteral("%"), &BrushDynamics::textureMinDepth);
            addInt(layout, QStringLiteral("dynTextureDepthJitter"), tr("Depth Jitter"), 0, 100,
                   QStringLiteral("%"), &BrushDynamics::textureDepthJitter);
            addControl(layout, QStringLiteral("dynTextureDepth"), tr("Depth Control"),
                       &BrushDynamics::textureDepthControl, &BrushDynamics::textureDepthFade);
            // Depth variance needs Texture Each Tip.
            QList<QWidget*> perTip = {dynWidgets_.value(QStringLiteral("dynTextureMinDepth")),
                                      dynWidgets_.value(QStringLiteral("dynTextureDepthJitter")),
                                      dynWidgets_.value(QStringLiteral("dynTextureDepthControl")),
                                      dynWidgets_.value(QStringLiteral("dynTextureDepthFade"))};
            dynRefreshers_.push_back([perTip](const BrushDynamics& d) {
                for (QWidget* w : perTip) {
                    w->setEnabled(d.textureEachTip);
                }
            });
        } else if (label == QLatin1String("Dual Brush")) {
            addCombo(layout, QStringLiteral("dynDualMode"), tr("Mode"),
                     {tr("Multiply"), tr("Darken"), tr("Overlay"), tr("Color Dodge"),
                      tr("Color Burn"), tr("Linear Burn"), tr("Hard Mix"), tr("Linear Height")},
                     &BrushDynamics::dualMode);
            addBool(layout, QStringLiteral("dynDualFlip"), tr("Flip"), &BrushDynamics::dualFlip);
            // The secondary tip: the round tips, then the Brushes library's
            // sampled tips. A bristle, erodible, or airbrush tip cannot be one.
            auto* tipRow = new QHBoxLayout();
            tipRow->addWidget(new QLabel(tr("Tip"), this));
            auto* tips = new QComboBox(this);
            tips->setObjectName(QStringLiteral("dynDualTip"));
            tipRow->addWidget(tips, 1);
            layout->addLayout(tipRow);
            dynWidgets_.insert(tips->objectName(), tips);
            auto* sampleSize = new QPushButton(tr("Use Sample Size"), this);
            sampleSize->setObjectName(QStringLiteral("dynDualUseSampleSize"));
            layout->addWidget(sampleSize, 0, Qt::AlignLeft);
            dynWidgets_.insert(sampleSize->objectName(), sampleSize);
            connect(tips, QOverload<int>::of(&QComboBox::currentIndexChanged), this,
                    [this, tips](int index) {
                        if (index < 0) {
                            return;
                        }
                        const int round = tips->itemData(index, kDualRoundRole).toInt();
                        if (round >= 0 && round < int(kStandardTips.size())) {
                            const StandardTip tip = kStandardTips[size_t(round)];
                            updateDynamics([tip](BrushDynamics& d) {
                                d.dualSize = tip.size;
                                d.dualHardness = tip.hardness;
                                d.dualTip.clear();
                                d.dualTipName.clear();
                            });
                            return;
                        }
                        const QByteArray native = tips->itemData(index, kDualNativeRole).toByteArray();
                        const QString name = tips->itemData(index, kDualNameRole).toString();
                        const int size = tips->itemData(index, kDualSizeRole).toInt();
                        updateDynamics([native, name, size](BrushDynamics& d) {
                            if (d.dualTip != native && size > 0) {
                                d.dualSize = std::clamp(size, 1, 5000);
                            }
                            d.dualTip = native;
                            d.dualTipName = name;
                        });
                    });
            connect(sampleSize, &QPushButton::clicked, this, [this] {
                updateDynamics([](BrushDynamics& d) {
                    int size = 0;
                    dualTipKey(d.dualTip, &size);
                    if (size > 0) {
                        d.dualSize = std::clamp(size, 1, 5000);
                    }
                });
            });
            dynRefreshers_.push_back([tips, sampleSize](const BrushDynamics& d) {
                fillDualTips(*tips, d);
                sampleSize->setEnabled(!d.dualTip.isEmpty());
            });
            connect(&PresetStore::current(), &PresetStore::changed, this, [this](int type) {
                if (type == int(PresetType::Brushes)) {
                    refreshDynamics();
                }
            });
            addInt(layout, QStringLiteral("dynDualSize"), tr("Size"), 1, 5000, tr(" px"),
                   &BrushDynamics::dualSize);
            addInt(layout, QStringLiteral("dynDualSpacing"), tr("Spacing"), 1, 1000,
                   QStringLiteral("%"), &BrushDynamics::dualSpacing);
            addInt(layout, QStringLiteral("dynDualScatter"), tr("Scatter"), 0, 1000,
                   QStringLiteral("%"), &BrushDynamics::dualScatter);
            addBool(layout, QStringLiteral("dynDualBothAxes"), tr("Both Axes"),
                    &BrushDynamics::dualBothAxes);
            addInt(layout, QStringLiteral("dynDualCount"), tr("Count"), 1, 16, QString(),
                   &BrushDynamics::dualCount);
        } else {
            QString about;
            if (label == QLatin1String("Noise")) {
                about = tr("Adds grain to the soft edges of the tip.");
            } else if (label == QLatin1String("Wet Edges")) {
                about = tr("Builds paint up along the stroke's edges, like watercolor.");
            } else if (label == QLatin1String("Build-up")) {
                about = tr("Builds up paint while the mouse button is held (Airbrush).");
            } else if (label == QLatin1String("Smoothing")) {
                about = tr("Curves the stroke through the pointer's samples.");
            } else {
                about = tr("Keeps the current texture pattern and scale when a brush "
                           "preset is chosen.");
            }
            auto* note = new QLabel(about, page);
            note->setObjectName(QStringLiteral("brushSetNote"));
            note->setWordWrap(true);
            layout->addWidget(note);
        }
        layout->addStretch(1);
        pages_->addWidget(page);
    }
}

void BrushPanel::updateDynamics(const std::function<void(BrushDynamics&)>& edit)
{
    if (!paint_) {
        return;
    }
    BrushDynamics d = paint_->dynamics();
    edit(d);
    paint_->setDynamics(d);
    refreshDynamics();
}

QListWidgetItem* BrushPanel::selectedSetItem() const
{
    if (!sets_) {
        return nullptr;
    }
    QListWidgetItem* item = sets_->currentItem();
    if (!item || item == buildUp_) {
        return nullptr;
    }
    return isLockableSet(item->data(Qt::UserRole).toString()) ? item : nullptr;
}

void BrushPanel::setSelectedSetLock(bool locked)
{
    QListWidgetItem* item = selectedSetItem();
    if (!paint_ || !item) {
        return;
    }
    BrushDynamics d = paint_->dynamics();
    d.*setLock(item->data(Qt::UserRole).toString()) = locked;
    paint_->setDynamics(d);
    refreshDynamics();
}

void BrushPanel::refreshDynamics()
{
    if (!paint_ || !sets_) {
        return;
    }
    const BrushDynamics d = paint_->dynamics();
    for (auto& refresh : dynRefreshers_) {
        refresh(d);
    }
    for (int i = 0; i < sets_->count(); ++i) {
        QListWidgetItem* item = sets_->item(i);
        if (!item || item == buildUp_) {
            continue;
        }
        const QString name = item->data(Qt::UserRole).toString();
        if (name == QLatin1String("tip")) {
            continue;
        }
        bool BrushDynamics::* flag = setFlag(name);
        bool BrushDynamics::* lock = setLock(name);
        const bool enabled = flag ? d.*flag : paintToggle(*paint_, name);
        const bool locked = lock && d.*lock;
        const QSignalBlocker block(sets_);
        item->setCheckState(enabled ? Qt::Checked : Qt::Unchecked);
        item->setIcon(locked ? padlockIcon(true) : QIcon());
    }
    if (lockButton_) {
        QListWidgetItem* item = selectedSetItem();
        lockButton_->setEnabled(item != nullptr);
        bool locked = false;
        if (item) {
            locked = d.*setLock(item->data(Qt::UserRole).toString());
        }
        lockButton_->setChecked(locked);
    }
}

void BrushPanel::setController(ToolController* controller)
{
    controller_ = controller;
    paint_ = controller ? controller->optionsFor<PaintOptions>(ToolId::Brush) : nullptr;
    if (controller_) {
        connect(controller_, &ToolController::activeToolChanged, this, [this] { refresh(); });
        connect(controller_, &ToolController::brushSizeChanged, this, [this] { refresh(); });
        connect(controller_, &ToolController::brushTipChanged, this, [this] { refresh(); });
        connect(controller_, &ToolController::paintSettingsChanged, this,
                [this] { refreshAirbrush(); });
    }
    refresh();
}

// The Build-up row follows the shared flag when the options bar or
// `Shift+Alt+P` changes it. The list's signals are blocked, or setting the
// check state would write the same value back through `itemChanged`.
void BrushPanel::refreshAirbrush()
{
    if (!paint_ || !buildUp_) {
        return;
    }
    if (QWidget* list = buildUp_->listWidget()) {
        const QSignalBlocker block(list);
        buildUp_->setCheckState(paint_->airbrush() ? Qt::Checked : Qt::Unchecked);
    }
}

void BrushPanel::refresh()
{
    if (!paint_) {
        return;
    }
    refreshAirbrush();
    refreshDynamics();
    size_->setValue(paint_->size());
    hardness_->setValue(paint_->hardness());
    angle_->setValue(paint_->tipAngle());
    roundness_->setValue(paint_->roundness());
    spacing_->setValue(paint_->spacing());
    {
        const QSignalBlocker be(bristleEnabled_);
        const QSignalBlocker bs(bristleShape_);
        const QSignalBlocker bd(bristleDensity_);
        const QSignalBlocker bl(bristleLength_);
        const QSignalBlocker bt(bristleThickness_);
        const QSignalBlocker bk(bristleStiffness_);
        bristleEnabled_->setChecked(paint_->bristleEnabled());
        bristleShape_->setCurrentIndex(bristleShape_->findData(paint_->bristleShape()));
        bristleDensity_->setValue(paint_->bristleDensity());
        bristleLength_->setValue(paint_->bristleLength());
        bristleThickness_->setValue(paint_->bristleThickness());
        bristleStiffness_->setValue(paint_->bristleStiffness());
    }
    const bool bristle = paint_->bristleEnabled();
    bristleShape_->setEnabled(bristle);
    bristleDensity_->setEnabled(bristle);
    bristleLength_->setEnabled(bristle);
    bristleThickness_->setEnabled(bristle);
    bristleStiffness_->setEnabled(bristle);
    hardness_->setEnabled(!bristle && paint_->sampledSize() == 0 && paint_->media().kind != 1);
    refreshMediaTips();
    roundness_->setEnabled(!bristle);
    {
        const QSignalBlocker bx(flipX_);
        const QSignalBlocker by(flipY_);
        flipX_->setChecked(paint_->flipX());
        flipY_->setChecked(paint_->flipY());
    }
    shape_->setShape(paint_->angle(), paint_->roundness());
    refreshPreview();
}

void BrushPanel::refreshPreview()
{
    if (!paint_ || !preview_) {
        return;
    }
    bristlePreview_->setVisible(paint_->bristleEnabled());
    bristlePreview_->setTip(paintTip(*paint_));
    // The preview paints the tip through the engine, capped so a huge brush
    // still fits the strip, then takes the active theme's ink.
    PaintTip tip = paintTip(*paint_);
    tip.diameter = std::min(tip.diameter, preview_->height() - 12);
    const int w = std::max(preview_->width(), 120);
    const int h = preview_->height();
    if (!paint_->sampledPreview().isNull()) {
        preview_->setPixmap(
            QPixmap::fromImage(brushPreviewInk(paint_->sampledPreview(), tipInk(*this)))
                .scaled(w, h - 8, Qt::KeepAspectRatio, Qt::SmoothTransformation));
        return;
    }
    const ::rust::Vec<std::uint8_t> rgba = brush_tip_preview(tip, w, h);
    if (rgba.size() == static_cast<size_t>(w) * h * 4) {
        const QImage image(rgba.data(), w, h, w * 4, QImage::Format_RGBA8888);
        preview_->setPixmap(QPixmap::fromImage(brushPreviewInk(image.copy(), tipInk(*this))));
    }
}

QImage BrushPanel::previewForTest() const
{
    return preview_->pixmap().toImage();
}

void BrushPanel::updateTipIcons()
{
    const QColor ink = tipInk(*this);
    for (size_t i = 0; i < tipButtons_.size() && i < kStandardTips.size(); ++i) {
        tipButtons_[i]->setIcon(tipIcon(kStandardTips[i], ink));
    }
}

void BrushPanel::changeEvent(QEvent* event)
{
    QWidget::changeEvent(event);
    if (event->type() == QEvent::PaletteChange || event->type() == QEvent::StyleChange) {
        updateTipIcons();
        refreshPreview();
    }
}

} // namespace pictura

#include "moc_brush_panel.cpp"
