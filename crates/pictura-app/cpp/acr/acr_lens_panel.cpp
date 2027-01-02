#include "acr_panels.h"
#include "raw_workflow.h"
#include <QtGui/QCursor>
#include <QtGui/QPixmap>
#include "acr_panel_icons.h"
#include <QtWidgets/QHBoxLayout>
#include "acr_settings.h"

#include <QtCore/QFile>
#include <QtCore/QJsonDocument>
#include <QtCore/QJsonObject>
#include <QtCore/QSettings>
#include <QtWidgets/QFileDialog>
#include <QtWidgets/QMenu>
#include <QtWidgets/QMessageBox>
#include <QtWidgets/QToolButton>
#include <QtGui/QColor>
#include <QtWidgets/QLabel>
#include <QtWidgets/QVBoxLayout>

namespace pictura {

namespace {
const QList<QColor> kPurpleHues = {QColor(0, 159, 184), QColor(37, 89, 175), QColor(166, 88, 225),
                                   QColor(215, 72, 152), QColor(163, 91, 29)};
const QList<QColor> kGreenHues = {QColor(163, 91, 29), QColor(101, 139, 23), QColor(0, 190, 79),
                                  QColor(15, 160, 155), QColor(15, 120, 171)};

QLabel* cue(RawGlyph glyph, const QString& name, const QString& text, QWidget* parent)
{
    auto* label = new QLabel(parent);
    label->setObjectName(name);
    label->setToolTip(text);
    label->setAccessibleName(text);
    const int size = Theme::scaled(18);
    label->setPixmap(rawGlyph(glyph).pixmap(size, size));
    return label;
}

const QList<QColor> kPurpleRamp = {QColor(0x33, 0x33, 0x33), QColor(0x9b, 0x4f, 0xc0)};
const QList<QColor> kGreenRamp = {QColor(0x33, 0x33, 0x33), QColor(0x3f, 0xae, 0x4a)};
} // namespace

AcrLensPanel::AcrLensPanel(AcrSettings* settings, QWidget* parent, bool raw)
    : AcrPanel(settings, parent)
{
    auto* column = new QVBoxLayout(this);
    column->setContentsMargins(0, 0, 0, 0);

    auto* banner = new QLabel(tr("Upright has moved to the new Transform tool."), this);
    banner->setWordWrap(true);
    auto* note = new QHBoxLayout;
    note->setContentsMargins(Theme::scaled(28), 4, Theme::scaled(28), 4);
    note->addWidget(cue(RawGlyph::Info, QStringLiteral("acrLensInfo"), tr("Information"), this));
    note->addWidget(banner, 1);
    column->addLayout(note);

    if (raw) {
        optics_ = new QWidget(this);
        column->addWidget(optics_);
        auto* controls = new QVBoxLayout(optics_);
        controls->setContentsMargins(0,0,0,0);
        settingKeys_ << "PkLn" << "PkLD" << "PkLV";
        addSection(controls, tr("Lens Profile"));
        addCheck(controls, "PkCA", tr("Remove Chromatic Aberration"))
            ->setToolTip(tr("Approximate edge chroma correction"));
        auto* enable = addCheck(controls, "LPEn", tr("Enable Profile Corrections"));
        auto* row = new QHBoxLayout;
        auto* setup = new QToolButton(this);
        setup->setText(tr("Setup…"));
        row->addWidget(setup);
        profileLabel_ = new QLabel(this);
        profileLabel_->setTextFormat(Qt::PlainText);
        profileLabel_->setWordWrap(true);
        profileLabel_->setSizePolicy(QSizePolicy::Ignored, QSizePolicy::Preferred);
        row->addWidget(profileLabel_, 1);
        controls->addLayout(row);
        connect(setup, &QToolButton::clicked, this, &AcrLensPanel::browseProfiles);
        auto* distortion = addSlider(controls, "PkDA", tr("Distortion"), 0, 200, 0, 100);
        addSlider(controls, "PkVA", tr("Vignetting"), 0, 200, 0, 100);
        connect(enable, &AcrCheck::toggled, this, [this] {
            syncProfile();
            emit profileChanged();
        });
        connect(distortion, &AcrSlider::valueChanged, this, &AcrLensPanel::profileChanged);
        syncProfile();
    }
    addSection(column, tr("Distortion"));
    auto* distortion = new QHBoxLayout;
    distortion->addWidget(
        cue(RawGlyph::Barrel, QStringLiteral("acrBarrel"), tr("Barrel distortion"), this), 0,
        Qt::AlignBottom);
    auto* amount = new QVBoxLayout;
    const QColor grey(144, 144, 144);
    addSlider(amount, acr::Distortion, tr("Amount"), -100, 100, 0, 0, {grey, grey});
    distortion->addLayout(amount, 1);
    distortion->addWidget(cue(RawGlyph::Pincushion, QStringLiteral("acrPincushion"),
                              tr("Pincushion distortion"), this),
                          0, Qt::AlignBottom);
    column->addLayout(distortion);

    addSection(column, tr("Defringe"));
    auto* sample = new QToolButton(this);
    sample->setText(tr("Sample Fringe"));
    sample->setToolTip(tr("Pick a green or purple fringe in the image"));
    connect(sample, &QToolButton::clicked, this, &AcrLensPanel::fringeSampleRequested);
    column->addWidget(sample, 0, Qt::AlignHCenter);
    addSlider(column, acr::DefringePurpleAmount, tr("Purple Amount"), 0, 100, 0, 0, kPurpleRamp);
    addRangeSlider(column, acr::DefringePurpleHueLo, acr::DefringePurpleHueHi, tr("Purple Hue"), 0,
                   100, 0, 30, 70, kPurpleHues);
    column->addSpacing(Theme::scaled(8));
    addSlider(column, acr::DefringeGreenAmount, tr("Green Amount"), 0, 100, 0, 0, kGreenRamp);
    addRangeSlider(column, acr::DefringeGreenHueLo, acr::DefringeGreenHueHi, tr("Green Hue"), 0,
                   100, 0, 40, 60, kGreenHues);

    addSection(column, tr("Vignetting"));
    vignette_ = addSlider(column, acr::LensVignetteAmount, tr("Amount"), -100, 100, 0, 0,
                          {Qt::black, Qt::white});
    midpoint_ =
        addSlider(column, acr::LensVignetteMidpoint, tr("Midpoint"), 0, 100, 0, 50, {grey, grey});
    for (auto* slider : findChildren<AcrSlider*>()) {
        slider->setValueFill(false);
    }
    midpoint_->setEnabled(vignette_->value() != 0);
    connect(vignette_, &AcrSlider::valueChanged, this,
            [this] { midpoint_->setEnabled(vignette_->value() != 0); });

    column->addStretch(1);
}

void AcrLensPanel::reloadFromSettings()
{
    AcrPanel::reloadFromSettings();
    syncProfile();
    midpoint_->setEnabled(vignette_->value() != 0);
}

void AcrLensPanel::sampleFringe(const QColor& color)
{
    const int hue = color.hsvHue();
    const bool purple = hue >= 240;
    if (!purple && (hue < 60 || hue > 180))
        return;
    const int center = qBound(5, qRound((hue - (purple ? 240 : 60)) / 1.2), 95);
    settings_->setInt(purple ? acr::DefringePurpleHueLo : acr::DefringeGreenHueLo, center - 5);
    settings_->setInt(purple ? acr::DefringePurpleHueHi : acr::DefringeGreenHueHi, center + 5);
    settings_->setInt(purple ? acr::DefringePurpleAmount : acr::DefringeGreenAmount,
                      qMax(1, qRound(color.hsvSaturationF() * 100)));
    reloadFromSettings();
    emit changed();
}

void AcrLensPanel::setCameraInfo(QString camera, QString lens, bool rendered)
{
    if (optics_)
        optics_->setVisible(!rendered);
    camera_ = camera;
    lens_ = lens;
    syncProfile();
}

void AcrLensPanel::syncProfile()
{
    if (!profileLabel_)
        return;
    const bool ready = !settings_->raw("PkLD").isEmpty() && !settings_->raw("PkLV").isEmpty();
    const bool active = ready && settings_->boolValue("LPEn");
    profileLabel_->setText(ready ? settings_->textValue("PkLn") : tr("Choose a local profile"));
    profileLabel_->setToolTip(tr("Pictura approximation for %1 %2").arg(camera_, lens_));
    findChild<AcrCheck*>(QStringLiteral("LPEn"))->setEnabled(ready);
    for (const auto* key : {"PkDA", "PkVA"})
        findChild<AcrSlider*>(QString::fromLatin1(key))->setEnabled(active);
}

void AcrLensPanel::selectProfile(const QVariantMap& profile)
{
    const auto id = profile.value("make").toString() + " " + profile.value("model").toString() +
                    " / " + profile.value("name").toString();
    settings_->setText("PkLn", id);
    settings_->setInt("PkLD", profile.value("distortion").toInt());
    settings_->setInt("PkLV", profile.value("vignette").toInt());
    settings_->setBool("LPEn", true);
    reloadFromSettings();
    emit profileChanged();
    emit changed();
}

bool AcrLensPanel::importProfile(const QString& path)
{
    QFile file(path);
    if (!profileLabel_ || !file.open(QIODevice::ReadOnly) || file.size() > 65536)
        return false;
    auto obj = QJsonDocument::fromJson(file.read(65537)).object();
    if (obj.value("version").toInt() != 1)
        return false;
    if (!obj.contains("name"))
        obj.insert("name", tr("Standard"));
    for (const auto* key : {"make", "model", "name"}) {
        const auto text = obj.value(key).toString().trimmed();
        if (text.isEmpty() || text.size() > 80 || text.contains(QChar::Null))
            return false;
        obj.insert(key, text);
    }
    for (const auto* key : {"distortion", "vignette"}) {
        const int value = obj.value(key).toInt(101);
        if (value < -100 || value > 100)
            return false;
    }
    const auto profile = obj.toVariantMap();
    auto prefs = rawPreferences();
    auto library = prefs.value(QStringLiteral("Raw/LensProfiles")).toMap();
    const auto id = obj.value("make").toString() + "/" + obj.value("model").toString() + "/" +
                    obj.value("name").toString();
    library.insert(id, profile);
    prefs.setValue(QStringLiteral("Raw/LensProfiles"), library);
    selectProfile(profile);
    return true;
}

void AcrLensPanel::browseProfiles()
{
    QMenu menu(this);
    auto* match = menu.addAction(tr("Auto match"));
    QVariantMap candidate;
    QMap<QString, QMenu*> makes;
    QMap<QString, QMenu*> models;
    const auto library = rawPreferences().value(QStringLiteral("Raw/LensProfiles")).toMap();
    for (const auto& item : library) {
        const auto entry = item.toMap();
        const auto make = entry.value("make").toString();
        const auto model = entry.value("model").toString();
        const auto id = make + "/" + model;
        if (!makes.contains(make))
            makes.insert(make, menu.addMenu(make));
        if (!models.contains(id))
            models.insert(id, makes.value(make)->addMenu(model));
        auto* action = models.value(id)->addAction(entry.value("name").toString());
        connect(action, &QAction::triggered, this, [this, entry] { selectProfile(entry); });
        if (!model.isEmpty() && lens_.contains(model, Qt::CaseInsensitive) &&
            (camera_.contains(make, Qt::CaseInsensitive) ||
             lens_.contains(make, Qt::CaseInsensitive)))
            candidate = entry;
    }
    match->setEnabled(!candidate.isEmpty());
    auto* load = menu.addAction(tr("Import Pictura lens profile…"));
    auto* selected = menu.exec(QCursor::pos());
    if (selected == match)
        selectProfile(candidate);
    else if (selected == load) {
        const auto path = QFileDialog::getOpenFileName(this, tr("Import lens profile"), {},
                                                       tr("Pictura lens profile (*.json)"));
        if (!path.isEmpty() && !importProfile(path))
            QMessageBox::warning(
                this, tr("Unsupported profile"),
                tr("Use Pictura JSON version 1 with make, model, distortion and vignette. "
                   "Coefficients must be integers between -100 and 100."));
    }
}

} // namespace pictura
