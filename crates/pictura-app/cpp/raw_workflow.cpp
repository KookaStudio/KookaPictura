#include "raw_workflow.h"
#include "api/document_bridge.h"
#include "api/filters_bridge.h"
#include <QCheckBox>
#include <QComboBox>
#include <QCryptographicHash>
#include <QDialogButtonBox>
#include <QFileDialog>
#include <QFileInfo>
#include <QFormLayout>
#include <QHBoxLayout>
#include <QMessageBox>
#include <QPushButton>
#include <QSpinBox>
#include <QStandardPaths>

namespace pictura {
QSettings rawPreferences()
{
    return QSettings(
        QStandardPaths::writableLocation(QStandardPaths::GenericConfigLocation) + "/kooka-pictura/raw.ini",
        QSettings::IniFormat);
}

bool rawAutoDevelop(const QString& path)
{
    return QStringList { "jpg", "jpeg", "jpe", "tiff", "tif" }.contains(QFileInfo(path).suffix().toLower())
        && rawPreferences().value("PicturaRaw/autoRendered", false).toBool();
}

QMap<QString, QString> rawInfo(PictureView* view)
{
    QMap<QString, QString> info;
    if (view)
        for (const QString& row : photo_info(*view)) {
            const auto i = row.indexOf('\t');
            if (i > 0)
                info.insert(row.left(i), row.mid(i + 1));
        }
    return info;
}

static QString defaultKey(const QMap<QString, QString>& info, int scope)
{
    QStringList fields;
    for (const auto& key : QStringList { "camera", "serial", "iso" }.mid(0, scope)) {
        auto value = info.value(key);
        if (value.isEmpty() && (key != "serial" || scope != 3))
            return { };
        fields << value;
    }
    return "PicturaRaw/defaults/" + QString::number(scope) + "-"
        + QString::fromLatin1(
            QCryptographicHash::hash(fields.join('\n').toUtf8(), QCryptographicHash::Sha256).toHex());
}

QString rawDefault(const QMap<QString, QString>& info)
{
    auto store = rawPreferences();
    for (int scope = 3; scope >= 0; --scope) {
        const auto key = defaultKey(info, scope);
        if (!key.isEmpty() && store.contains(key))
            return store.value(key).toString();
    }
    return { };
}

void saveRawDefault(const QMap<QString, QString>& info, int scope, const QString& text)
{
    const auto key = defaultKey(info, scope);
    if (key.isEmpty())
        return;
    if (text.isNull())
        rawPreferences().remove(key);
    else
        rawPreferences().setValue(key, text);
}

static QDialogButtonBox* dialogButtons(QDialog* d)
{
    auto* box = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel, d);
    QObject::connect(box, &QDialogButtonBox::rejected, d, &QDialog::reject);
    return box;
}

QSet<int> chooseRawGroups(QWidget* parent)
{
    QDialog d(parent);
    d.setWindowTitle(QObject::tr("Choose Settings"));
    auto* form = new QFormLayout(&d);
    QList<QCheckBox*> groups;
    for (const auto& group : QStringList { QObject::tr("Basic"), QObject::tr("White Balance"),
             QObject::tr("Tone Curve"), QObject::tr("Detail"), QObject::tr("Color and Toning"),
             QObject::tr("Lens and Transform"), QObject::tr("Effects"),
             QObject::tr("Local Adjustments and Crop"), QObject::tr("Calibration and Other") }) {
        auto* box = new QCheckBox(group, &d);
        box->setChecked(true);
        groups << box;
        form->addRow(box);
    }
    auto* buttons = dialogButtons(&d);
    QObject::connect(buttons, &QDialogButtonBox::accepted, &d, &QDialog::accept);
    form->addRow(buttons);
    QSet<int> result;
    if (d.exec() == QDialog::Accepted)
        for (int i = 0; i < groups.size(); ++i)
            if (groups.at(i)->isChecked())
                result.insert(i);
    return result;
}

static int rawGroup(const QByteArray& key)
{
    using namespace acr;
    if (QList<QByteArray> { Exposure, Contrast, Highlights, Shadows, Whites, Blacks, Clarity, Vibrance,
            Saturation, Dehaze, CameraProfile, "CP_D", "PkTx", "PkPR", "PkPG", "PkPB", "PkPA" }
            .contains(key))
        return 0;
    if (key == WBal || key == Temp || key == Tint)
        return 1;
    if (key.startsWith("PC_") || key.startsWith("Crv"))
        return 2;
    if (key.startsWith("Shp") || key == SharpenAmount || key.startsWith("LNR") || key.startsWith("CNR"))
        return 3;
    if (key.startsWith("ST") || key.startsWith("GM") || key.startsWith("HA") || key.startsWith("SA")
        || key.startsWith("LA") || key == GrayScale)
        return 4;
    if (key.startsWith("Per") || key.startsWith("Vig") || key.startsWith("Df") || key.startsWith("DP")
        || key == "LPEn" || key.startsWith("Ln") || key.startsWith("PkL") || key == "PkDA" || key == "PkVA" || key == "PkCA"
        || key == Distortion)
        return 5;
    if (key.startsWith("PCV") || key.startsWith("GRN"))
        return 6;
    if (key == Tools)
        return 7;
    return 8;
}

void copyRawGroups(AcrSettings& target, const AcrSettings& source, const QSet<int>& groups)
{
    for (const auto& key : target.keys())
        if (groups.contains(rawGroup(key)))
            target.remove(key);
    for (const auto& key : source.keys())
        if (groups.contains(rawGroup(key)))
            target.setRaw(key, source.raw(key));
}

RawWorkflowDialog::RawWorkflowDialog(const QJsonObject& o, QWidget* parent)
    : QDialog(parent)
{
    setObjectName("rawWorkflowDialog");
    setWindowTitle(tr("Workflow Options"));
    auto* form = new QFormLayout(this);
    auto combo = [&](const QString& name, const QStringList& items, int index) {
        auto* box = new QComboBox(this);
        box->setObjectName(name);
        box->addItems(items);
        box->setCurrentIndex(index);
        return box;
    };
    profile_ = combo("rawProfile", { "sRGB" }, 0);
    profile_->setEditable(true);
    profile_->setEditText(o.value("profile").toString("sRGB"));
    auto* browse = new QPushButton(tr("Browse…"), this);
    connect(browse, &QPushButton::clicked, this, [this] {
        const auto path = QFileDialog::getOpenFileName(
            this, tr("RGB output profile"), { }, tr("ICC profile (*.icc *.icm *.ICC *.ICM)"));
        if (!path.isEmpty())
            profile_->setEditText(path);
    });
    auto* line = new QHBoxLayout;
    line->addWidget(profile_, 1);
    line->addWidget(browse);
    form->addRow(tr("Space"), line);
    depth_ = combo("rawDepth", { "8", "16" }, o.value("depth").toInt(16) == 16);
    form->addRow(tr("Bits per channel"), depth_);
    auto spin = [&](const QString& key, const QString& name, const QString& title, int limit) {
        auto* s = new QSpinBox(this);
        s->setObjectName(name);
        s->setRange(0, limit);
        s->setSpecialValueText(tr("Original"));
        s->setValue(o.value(key).toInt());
        form->addRow(title, s);
        return s;
    };
    width_ = spin("width", "rawWidth", tr("Width (px)"), 300000);
    height_ = spin("height", "rawHeight", tr("Height (px)"), 300000);
    ppi_ = spin("ppi", "rawPpi", tr("Resolution (ppi)"), 9999);
    target_ = combo("rawTarget", { tr("None"), tr("Screen"), tr("Matte Paper"), tr("Glossy Paper") },
        o.value("target").toInt());
    amount_ = combo("rawAmount", { tr("Low"), tr("Standard"), tr("High") }, o.value("amount").toInt(2) - 1);
    form->addRow(tr("Sharpen for"), target_);
    form->addRow(tr("Amount"), amount_);
    amount_->setEnabled(target_->currentIndex() != 0);
    connect(
        target_, &QComboBox::currentIndexChanged, amount_, [this](int i) { amount_->setEnabled(i != 0); });
    enhance_ = new QCheckBox(tr("Enhance Details (local approximation)"), this);
    enhance_->setObjectName("rawEnhance");
    enhance_->setChecked(o.value("enhance").toBool());
    form->addRow(enhance_);
    object_ = new QCheckBox(tr("Open as Smart Objects by default (8-bit sRGB)"), this);
    object_->setChecked(rawPreferences().value("PicturaRaw/object", false).toBool());
    form->addRow(object_);
    auto* buttons = dialogButtons(this);
    connect(buttons, &QDialogButtonBox::accepted, this, [this] {
        if ((width_->value() == 0) != (height_->value() == 0)) {
            QMessageBox::warning(
                this, windowTitle(), tr("Enter both pixel dimensions or leave both at Original."));
            return;
        }
        accept();
    });
    form->addRow(buttons);
}
QJsonObject RawWorkflowDialog::options() const
{
    return { { "profile", profile_->currentText().trimmed() }, { "depth", depth_->currentText().toInt() },
        { "width", width_->value() }, { "height", height_->value() }, { "ppi", ppi_->value() },
        { "target", target_->currentIndex() }, { "amount", amount_->currentIndex() + 1 },
        { "enhance", enhance_->isChecked() }, { "object", object_->isChecked() } };
}
}
