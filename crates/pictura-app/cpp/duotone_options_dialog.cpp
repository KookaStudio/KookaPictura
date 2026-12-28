#include "accessibility.h"
#include "duotone_options_dialog.h"

#include "api/document_bridge.h"
#include "color_picker_dialog.h"
#include "dialogs.h"

#include <QtCore/QFile>
#include <QtCore/QFileInfo>
#include <QtCore/QJsonArray>
#include <QtCore/QJsonDocument>
#include <QtCore/QSaveFile>
#include <QtCore/QSignalBlocker>
#include <QtCore/QStringList>
#include <QtGui/QIcon>
#include <QtGui/QMouseEvent>
#include <QtGui/QPainter>
#include <QtGui/QPixmap>
#include <QtGui/QPolygonF>
#include <QtWidgets/QCheckBox>
#include <QtWidgets/QComboBox>
#include <QtWidgets/QDialogButtonBox>
#include <QtWidgets/QDoubleSpinBox>
#include <QtWidgets/QFileDialog>
#include <QtWidgets/QFormLayout>
#include <QtWidgets/QGroupBox>
#include <QtWidgets/QHBoxLayout>
#include <QtWidgets/QLabel>
#include <QtWidgets/QLineEdit>
#include <QtWidgets/QPushButton>
#include <QtWidgets/QVBoxLayout>

#include <algorithm>
#include <array>
#include <bitset>
#include <cmath>
#include <functional>
#include <vector>

namespace pictura {
namespace {

constexpr std::array<int, 13> kCurveInputs{0, 5, 10, 20, 30, 40, 50, 60, 70, 80, 90, 95, 100};

QJsonObject objectFrom(const QString& text)
{
    return QJsonDocument::fromJson(text.toUtf8()).object();
}

QColor shownColor(const QJsonObject& color)
{
    const auto rgb = color.value(QStringLiteral("rgb")).toArray();
    return rgb.size() == 3 ? QColor(rgb.at(0).toInt(), rgb.at(1).toInt(), rgb.at(2).toInt())
                           : QColor(Qt::black);
}

QJsonObject rgbColor(const QColor& color)
{
    const int r = color.red(), g = color.green(), b = color.blue();
    return {{QStringLiteral("space"), 0},
            {QStringLiteral("components"), QJsonArray{r * 257, g * 257, b * 257, 0}},
            {QStringLiteral("rgb"), QJsonArray{r, g, b}}};
}

void showSwatch(QPushButton& button, const QColor& color)
{
    QPixmap swatch(24, 16);
    swatch.fill(color);
    button.setIcon(QIcon(swatch));
}

std::vector<int> combinationMasks(int plates)
{
    std::vector<int> out;
    for (int mask = 1; mask < (1 << plates); ++mask) {
        if (std::bitset<4>(mask).count() > 1) out.push_back(mask);
    }
    return out;
}

QString adoFilter()
{
    return QObject::tr("Duotone Options (*.ado *.ADO)");
}

class CurvePlot final : public QWidget {
public:
    explicit CurvePlot(QWidget* parent) : QWidget(parent)
    {
        setMinimumSize(220, 180);
        accessibility::setPaintedRole(this, QAccessible::Chart);
        setAccessibleName(tr("Ink density curve"));
    }

    void setCurve(const QJsonArray& points)
    {
        points_ = points;
        setAccessibleDescription(tr("%1 values. Edit density in the numeric fields.").arg(points.size()));
        update();
    }

    std::function<void(int, double)> edit;

protected:
    void paintEvent(QPaintEvent*) override
    {
        QPainter painter(this);
        painter.setRenderHint(QPainter::Antialiasing);
        const QRectF frame = graph();
        painter.fillRect(frame, palette().base());
        painter.setPen(palette().mid().color());
        painter.drawRect(frame);
        for (int i = 1; i < 4; ++i) {
            const double x = frame.left() + frame.width() * i / 4;
            const double y = frame.top() + frame.height() * i / 4;
            painter.drawLine(QPointF(x, frame.top()), QPointF(x, frame.bottom()));
            painter.drawLine(QPointF(frame.left(), y), QPointF(frame.right(), y));
        }
        QPolygonF points;
        for (size_t i = 0; i < kCurveInputs.size(); ++i) {
            const int output = points_.at(static_cast<qsizetype>(i)).toInt(-1);
            if (output >= 0) {
                points.append(QPointF(frame.left() + frame.width() * kCurveInputs[i] / 100,
                                     frame.bottom() - frame.height() * output / 1000));
            }
        }
        painter.setPen(QPen(palette().highlight().color(), 2));
        painter.drawPolyline(points);
        for (const QPointF& point : points) painter.drawEllipse(point, 3, 3);
    }

    void mousePressEvent(QMouseEvent* event) override
    {
        if (event->button() == Qt::LeftButton) adjust(event->position());
    }

    void mouseMoveEvent(QMouseEvent* event) override
    {
        if (event->buttons().testFlag(Qt::LeftButton)) adjust(event->position());
    }

private:
    QRectF graph() const { return QRectF(rect()).adjusted(10, 10, -10, -10); }

    void adjust(QPointF position)
    {
        if (!edit) return;
        const QRectF frame = graph();
        const double input = 100.0 * (position.x() - frame.left()) / frame.width();
        const auto nearest = std::min_element(kCurveInputs.begin(), kCurveInputs.end(),
                                             [input](int a, int b) {
            return std::abs(input - a) < std::abs(input - b);
        });
        const double density = 100.0 * (frame.bottom() - position.y()) / frame.height();
        edit(static_cast<int>(nearest - kCurveInputs.begin()), std::clamp(density, 0.0, 100.0));
    }

    QJsonArray points_;
};

} // namespace

DuotoneOptionsDialog::DuotoneOptionsDialog(const QString& initialSettings, QWidget* parent)
    : QDialog(parent)
{
    setObjectName(QStringLiteral("duotoneOptionsDialog"));
    setWindowTitle(tr("Duotone Options"));
    setWindowModality(Qt::WindowModal);
    auto* layout = new QVBoxLayout(this);
    auto* form = new QFormLayout;
    type_ = new QComboBox(this);
    type_->setObjectName(QStringLiteral("duotoneType"));
    type_->addItems({tr("Monotone"), tr("Duotone"), tr("Tritone"), tr("Quadtone")});
    form->addRow(tr("Type"), type_);
    preview_ = new QCheckBox(tr("Preview"), this);
    preview_->setObjectName(QStringLiteral("duotonePreview"));
    form->addRow(preview_);
    layout->addLayout(form);

    auto* inkGroup = new QGroupBox(tr("Inks"), this);
    auto* inkLayout = new QVBoxLayout(inkGroup);
    for (int i = 0; i < 4; ++i) {
        rows_[i] = new QWidget(inkGroup);
        auto* row = new QHBoxLayout(rows_[i]);
        row->setContentsMargins(0, 0, 0, 0);
        auto* label = new QLabel(tr("Ink %1").arg(i + 1), rows_[i]);
        names_[i] = new QLineEdit(rows_[i]);
        names_[i]->setMaxLength(63);
        names_[i]->setObjectName(QStringLiteral("duotoneInkName%1").arg(i));
        label->setBuddy(names_[i]);
        colors_[i] = new QPushButton(tr("Color…"), rows_[i]);
        colors_[i]->setObjectName(QStringLiteral("duotoneInkColor%1").arg(i));
        auto* curve = new QPushButton(tr("Curve…"), rows_[i]);
        curve->setObjectName(QStringLiteral("duotoneCurve%1").arg(i));
        row->addWidget(label);
        row->addWidget(names_[i], 1);
        row->addWidget(colors_[i]);
        row->addWidget(curve);
        inkLayout->addWidget(rows_[i]);
        connect(names_[i], &QLineEdit::textChanged, this, [this, i](const QString& name) {
            inks_[i].insert(QStringLiteral("name"), name);
        });
        connect(colors_[i], &QPushButton::clicked, this, [this, i] {
            const auto ink = inks_[i].value(QStringLiteral("color")).toObject();
            const auto color = ColorPickerDialog::getColor(shownColor(ink), this, tr("Ink Color"));
            if (color.isValid()) {
                inks_[i].insert(QStringLiteral("color"), rgbColor(color));
                showSwatch(*colors_[i], color);
                emit optionsChanged();
            }
        });
        connect(curve, &QPushButton::clicked, this, [this, i] { showCurve(i); });
    }
    layout->addWidget(inkGroup);

    overprintButton_ = new QPushButton(tr("Overprint Colors…"), this);
    overprintButton_->setObjectName(QStringLiteral("duotoneOverprints"));
    layout->addWidget(overprintButton_, 0, Qt::AlignLeft);
    connect(overprintButton_, &QPushButton::clicked, this, &DuotoneOptionsDialog::showOverprints);

    status_ = new QLabel(this);
    status_->setWordWrap(true);
    status_->hide();
    layout->addWidget(status_);
    auto* actions = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel, this);
    auto* load = actions->addButton(tr("Load…"), QDialogButtonBox::ActionRole);
    auto* save = actions->addButton(tr("Save…"), QDialogButtonBox::ActionRole);
    save->setObjectName(QStringLiteral("duotoneSavePreset"));
    layout->addWidget(actions);
    connect(actions, &QDialogButtonBox::accepted, this, &DuotoneOptionsDialog::accept);
    connect(actions, &QDialogButtonBox::rejected, this, &DuotoneOptionsDialog::reject);
    connect(load, &QPushButton::clicked, this, [this] {
        const auto path = QFileDialog::getOpenFileName(this, tr("Load Duotone Options"), {}, adoFilter());
        if (!path.isEmpty()) {
            const bool ok = loadPreset(path);
            status_->setText(tr("Could not load a supported Duotone Options file."));
            status_->setVisible(!ok);
        }
    });
    connect(save, &QPushButton::clicked, this, [this] {
        const auto path = getSaveFileName(this, tr("Save Duotone Options"), {},
                                          {adoFilter()}, nullptr, true, QStringLiteral("ado"));
        if (!path.isEmpty()) {
            const bool ok = savePreset(path);
            status_->setText(tr("Could not save the Duotone Options file. Check the names and path."));
            status_->setVisible(!ok);
        }
    });

    applySettings(objectFrom(duotone_default_settings(4)));
    applySettings(objectFrom(initialSettings));
    connect(type_, &QComboBox::currentIndexChanged, this, [this] {
        updateInkRows();
        emit optionsChanged();
    });
    connect(preview_, &QCheckBox::toggled, this, &DuotoneOptionsDialog::optionsChanged);
}

void DuotoneOptionsDialog::applySettings(const QJsonObject& settings)
{
    const int plates = settings.value(QStringLiteral("plates")).toInt();
    if (plates < 1 || plates > 4) return;
    const auto inks = settings.value(QStringLiteral("inks")).toArray();
    const auto overprints = settings.value(QStringLiteral("overprints")).toArray();
    const auto masks = combinationMasks(plates);
    if (inks.size() != plates || overprints.size() != static_cast<qsizetype>(masks.size())) return;

    const auto defaults = objectFrom(duotone_default_settings(4)).value(QStringLiteral("inks")).toArray();
    for (int i = 0; i < 4; ++i) {
        inks_[i] = (i < plates ? inks.at(i) : defaults.at(i)).toObject();
    }
    overprints_.fill(std::nullopt);
    for (size_t i = 0; i < masks.size(); ++i) {
        const int mask = masks[i];
        const auto color = overprints.at(static_cast<qsizetype>(i)).toObject();
        if (color != defaultOverprint(mask)) overprints_[mask] = color;
    }
    version_ = settings.value(QStringLiteral("version")).toInt(1);
    dotGain_ = settings.value(QStringLiteral("dot_gain")).toInt(20);
    const QSignalBlocker typeSignals(type_);
    type_->setCurrentIndex(plates - 1);
    updateInkRows();
}

void DuotoneOptionsDialog::updateInkRows()
{
    const int plates = type_->currentIndex() + 1;
    for (int i = 0; i < 4; ++i) {
        rows_[i]->setVisible(i < plates);
        names_[i]->setText(inks_[i].value(QStringLiteral("name")).toString());
        showSwatch(*colors_[i], shownColor(inks_[i].value(QStringLiteral("color")).toObject()));
    }
    overprintButton_->setEnabled(plates > 1);
}

QJsonObject DuotoneOptionsDialog::settings() const
{
    const int plates = type_->currentIndex() + 1;
    QJsonArray inks, overprints;
    for (int i = 0; i < plates; ++i) inks.append(inks_[i]);
    for (int mask : combinationMasks(plates)) overprints.append(overprintColor(mask));
    return {{QStringLiteral("version"), version_}, {QStringLiteral("plates"), plates},
            {QStringLiteral("dot_gain"), dotGain_}, {QStringLiteral("inks"), inks},
            {QStringLiteral("overprints"), overprints}};
}

QString DuotoneOptionsDialog::settingsJson() const
{
    return QString::fromUtf8(QJsonDocument(settings()).toJson(QJsonDocument::Compact));
}

QByteArray DuotoneOptionsDialog::encodedSettings() const
{
    return duotone_encode_preset(settingsJson());
}

bool DuotoneOptionsDialog::preview() const { return preview_->isChecked(); }

bool DuotoneOptionsDialog::loadPreset(const QString& path)
{
    if (!QFileInfo(path).isFile()) return false;
    QFile file(path);
    if (!file.open(QIODevice::ReadOnly)) return false;
    const auto decoded = duotone_decode_preset(file.read(525));
    if (decoded.isEmpty()) return false;
    applySettings(objectFrom(decoded));
    emit optionsChanged();
    return true;
}

bool DuotoneOptionsDialog::savePreset(const QString& path) const
{
    const auto encoded = encodedSettings();
    if (encoded.isEmpty()) return false;
    QSaveFile file(path);
    return file.open(QIODevice::WriteOnly) && file.write(encoded) == encoded.size() && file.commit();
}

void DuotoneOptionsDialog::accept()
{
    if (encodedSettings().isEmpty()) {
        status_->setText(tr("Ink names must fit within 63 MacRoman characters."));
        status_->show();
        return;
    }
    QDialog::accept();
}

void DuotoneOptionsDialog::showCurve(int ink)
{
    QDialog dialog(this);
    dialog.setObjectName(QStringLiteral("duotoneCurveDialog"));
    dialog.setWindowTitle(tr("Duotone Curve"));
    auto* rows = new QVBoxLayout(&dialog);
    auto* columns = new QHBoxLayout;
    rows->addLayout(columns);
    auto* plot = new CurvePlot(&dialog);
    columns->addWidget(plot, 1);
    auto* form = new QFormLayout;
    columns->addLayout(form);

    auto transfer = inks_[ink].value(QStringLiteral("transfer")).toArray();
    std::array<QDoubleSpinBox*, 13> inputs{};
    for (size_t i = 0; i < kCurveInputs.size(); ++i) {
        auto* field = new QDoubleSpinBox(&dialog);
        inputs[i] = field;
        field->setObjectName(QStringLiteral("duotonePoint%1").arg(static_cast<int>(i)));
        field->setDecimals(1);
        const bool endpoint = i == 0 || i + 1 == kCurveInputs.size();
        field->setRange(endpoint ? 0.0 : -0.1, 100.0);
        if (!endpoint) field->setSpecialValueText(tr("Auto"));
        field->setSuffix(QStringLiteral(" %"));
        field->setValue(transfer.at(static_cast<qsizetype>(i)).toInt() / 10.0);
        form->addRow(tr("%1% tone").arg(kCurveInputs[i]), field);
        connect(field, &QDoubleSpinBox::valueChanged, &dialog, [&, i](double value) {
            transfer[static_cast<qsizetype>(i)] = static_cast<int>(std::lround(value * 10));
            plot->setCurve(transfer);
        });
    }
    plot->setCurve(transfer);
    plot->edit = [&](int index, double value) { inputs[index]->setValue(value); };
    auto* actions = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel, &dialog);
    rows->addWidget(actions);
    connect(actions, &QDialogButtonBox::accepted, &dialog, &QDialog::accept);
    connect(actions, &QDialogButtonBox::rejected, &dialog, &QDialog::reject);
    if (runDialog(dialog, this) == QDialog::Accepted) {
        inks_[ink].insert(QStringLiteral("transfer"), transfer);
        emit optionsChanged();
    }
}

QJsonObject DuotoneOptionsDialog::defaultOverprint(int mask) const
{
    int r = 255, g = 255, b = 255;
    for (int i = 0; i < 4; ++i) {
        if ((mask & (1 << i)) == 0) continue;
        const auto color = shownColor(inks_[i].value(QStringLiteral("color")).toObject());
        r = (r * color.red() + 127) / 255;
        g = (g * color.green() + 127) / 255;
        b = (b * color.blue() + 127) / 255;
    }
    return rgbColor(QColor(r, g, b));
}

QJsonObject DuotoneOptionsDialog::overprintColor(int mask) const
{
    return overprints_[mask] ? *overprints_[mask] : defaultOverprint(mask);
}

void DuotoneOptionsDialog::showOverprints()
{
    QDialog dialog(this);
    dialog.setObjectName(QStringLiteral("duotoneOverprintDialog"));
    dialog.setWindowTitle(tr("Overprint Colors"));
    auto* layout = new QVBoxLayout(&dialog);
    auto* form = new QFormLayout;
    layout->addLayout(form);
    auto pending = overprints_;
    for (int mask : combinationMasks(type_->currentIndex() + 1)) {
        QStringList names;
        for (int i = 0; i < 4; ++i) {
            if ((mask & (1 << i)) != 0) {
                const auto name = inks_[i].value(QStringLiteral("name")).toString();
                names.append(name.isEmpty() ? tr("Ink %1").arg(i + 1) : name);
            }
        }
        auto* button = new QPushButton(tr("Color…"), &dialog);
        button->setObjectName(QStringLiteral("duotoneOverprint%1").arg(mask));
        showSwatch(*button, shownColor(overprintColor(mask)));
        form->addRow(names.join(QStringLiteral(" + ")), button);
        connect(button, &QPushButton::clicked, &dialog, [&, mask, button] {
            const auto color = pending[mask] ? *pending[mask] : defaultOverprint(mask);
            const auto picked = ColorPickerDialog::getColor(shownColor(color), &dialog, tr("Overprint Color"));
            if (!picked.isValid()) return;
            pending[mask] = rgbColor(picked);
            showSwatch(*button, picked);
        });
    }
    auto* actions = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel, &dialog);
    layout->addWidget(actions);
    connect(actions, &QDialogButtonBox::accepted, &dialog, &QDialog::accept);
    connect(actions, &QDialogButtonBox::rejected, &dialog, &QDialog::reject);
    if (runDialog(dialog, this) == QDialog::Accepted) {
        overprints_ = pending;
        emit optionsChanged();
    }
}

} // namespace pictura

#include "moc_duotone_options_dialog.cpp"
