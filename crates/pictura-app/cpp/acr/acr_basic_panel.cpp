#include "acr_panels.h"
#include "raw_workflow.h"
#include <QtGui/QCursor>
#include <QtGui/QPixmap>
#include "acr_settings.h"

#include <QtCore/QFile>
#include <QtCore/QJsonArray>
#include <QtCore/QJsonDocument>
#include <QtCore/QJsonObject>
#include <QtCore/QSettings>
#include <QtCore/QSignalBlocker>
#include <QtGui/QColor>
#include <QtWidgets/QComboBox>
#include <QtWidgets/QFileDialog>
#include <QtWidgets/QMenu>
#include <QtWidgets/QMessageBox>
#include <QtWidgets/QToolButton>
#include <cmath>
#include <QtWidgets/QHBoxLayout>
#include <QtWidgets/QPushButton>
#include <QtWidgets/QVBoxLayout>

namespace pictura {

namespace {
using Looks = QMap<QString, QList<int>>;
Looks looks(bool raw)
{
    Looks result = {{QStringLiteral("Embedded"), {100, 100, 100}},
                    {QStringLiteral("Pictura Standard"), {103, 101, 98}},
                    {QStringLiteral("Pictura Cool"), {90, 100, 110}},
                    {QStringLiteral("Pictura Warm"), {112, 102, 90}}};
    if (raw)
        result.insert(QStringLiteral("Pictura Portrait"), {107, 98, 97});
    const auto custom = rawPreferences().value(QStringLiteral("Raw/Looks")).toMap();
    for (auto it = custom.cbegin(); it != custom.cend(); ++it) {
        const auto rgb = it.value().toList();
        if (rgb.size() == 3 && !result.contains(it.key()))
            result.insert(it.key(), {rgb[0].toInt(), rgb[1].toInt(), rgb[2].toInt()});
    }
    return result;
}
void setGains(AcrSettings& settings, const QList<int>& gain)
{
    settings.remove("CP_D");
    settings.setInt("PkPR", gain.at(0));
    settings.setInt("PkPG", gain.at(1));
    settings.setInt("PkPB", gain.at(2));
}

// Rendered files in the filmstrip use the same stored units as native
// captures. This is the inverse of raw_develop::develop_rendered_pixels.
int storedTemperature(int relative)
{
    return 6500 + relative * (relative < 0 ? 45 : 435);
}

struct BasicKey {
    const QByteArray& key;
    bool isDouble;
};

const QColor kMidGray(0x80, 0x80, 0x80);
const QColor kDarkGray(0x0c, 0x0c, 0x0c);

const QList<QColor> kTemperatureRamp = {QColor(0x0f, 0x3d, 0x8c), QColor(0xf2, 0xd0, 0x6b)};
const QList<QColor> kTintRamp = {QColor(0x00, 0xc0, 0x30), QColor(0xff, 0x1f, 0xb0)};
const QList<QColor> kToneRamp = {Qt::black, Qt::white};
const QList<QColor> kBrightRamp = {kMidGray, Qt::white};
const QList<QColor> kContrastRamp = {kDarkGray, kDarkGray};

const QList<QColor> kSpectrumRamp = {Qt::red,  Qt::yellow,  Qt::green, Qt::cyan,
                                     Qt::blue, Qt::magenta, Qt::red};
} // namespace

AcrBasicPanel::AcrBasicPanel(AcrSettings* settings, QWidget* parent,
                             std::optional<AcrAsShot> asShot)
    : AcrPanel(settings, parent), asShot_(asShot)
{
    auto* column = new QVBoxLayout(this);
    column->setContentsMargins(0, 0, 0, 0);

    addCheck(column, acr::GrayScale, tr("Black && White"));
    settingKeys_ << "CP_D" << "PkPR" << "PkPG" << "PkPB";
    profile_ = addCombo(column, acr::CameraProfile, tr("Profile"),
                        looks(asShot_.has_value() && !rendered_).keys(), QStringLiteral("Embedded"));
    auto* browser = new QToolButton(profile_);
    browser->setText(tr("Browse…"));
    browser->setToolTip(tr("Pictura RGB looks and favorites. Import local JSON profiles."));
    profile_->layout()->addWidget(browser);
    connect(browser, &QToolButton::clicked, this, &AcrBasicPanel::browseProfiles);
    auto* box = profile_->findChild<QComboBox*>();
    box->setSizeAdjustPolicy(QComboBox::AdjustToMinimumContentsLengthWithIcon);
    box->setMinimumContentsLength(8);
    addSlider(column, "PkPA", tr("Profile Amount"), 0, 200, 0, 100, kBrightRamp);
    QList<AcrEnumItem> choices = {{tr("As Shot"), "AsSh"}, {tr("Auto"), "Auto"}};
    if (asShot_)
        choices.append(QList<AcrEnumItem>{{tr("Daylight"), "Dayl"},
                                          {tr("Cloudy"), "Clou"},
                                          {tr("Shade"), "Shad"},
                                          {tr("Tungsten"), "Tung"},
                                          {tr("Fluorescent"), "Fluo"},
                                          {tr("Flash"), "Flsh"}});
    choices.append(AcrEnumItem{tr("Custom"), "Cst "});
    lighting_ = choices;
    balance_ = addEnumCombo(column, acr::WBal, tr("White Balance"), choices);
    balance_->setToolTip(tr(
        "Auto estimates white balance from the opening image. Lighting presets are approximate."));
    connect(this, &AcrPanel::fieldEdited, this, [this](const QByteArray& key) {
        if (key == acr::Temp || key == acr::Tint) {
            if (rendered_ && key == acr::Temp)
                settings_->setInt(key, storedTemperature(settings_->intValue(key)));
            settings_->setRaw(acr::WBal, "Cst ");
            balance_->reloadFromStored("Cst ");
        } else if (key == acr::WBal) {
            applyBalance();
        } else if (key == acr::CameraProfile) {
            const auto gain = looks(asShot_.has_value() && !rendered_).value(profile_->value());
            if (!gain.isEmpty()) {
                setGains(*settings_, gain);
            } else {
                for (const auto* field : {"PkPR", "PkPG", "PkPB", "CP_D"})
                    settings_->remove(field);
            }
            reloadFromSettings();
        }
    });
    if (asShot_) {
        // ponytail: the colour stage's locus is stated for 1000–15000 K, so
        // settings above 15000 K render as 15000 K.
        addSlider(column, acr::Temp, tr("Temperature"), 2000.0, 50000.0, 0, asShot_->temperature,
                  kTemperatureRamp)
            ->setReciprocalScale(true);
        addSlider(column, acr::Tint, tr("Tint"), -150.0, 150.0, 0, asShot_->tint, kTintRamp);
    } else {
        addSlider(column, acr::Temp, tr("Temperature"), -100.0, 100.0, 0, 0, kTemperatureRamp);
        addSlider(column, acr::Tint, tr("Tint"), -100.0, 100.0, 0, 0, kTintRamp);
    }

    addSeparator(column);

    auto* links = new QHBoxLayout;
    links->addStretch(1);
    auto* autoButton = new QPushButton(tr("Auto"), this);
    autoButton->setFlat(true);
    autoButton->setObjectName(QStringLiteral("acrAutoTone"));
    autoButton->setToolTip(tr("Estimate tone from the opening image histogram (approximate)"));
    auto* defaultButton = new QPushButton(tr("Default"), this);
    defaultButton->setFlat(true);
    links->addWidget(autoButton);
    links->addWidget(defaultButton);
    links->addStretch(1);
    column->addLayout(links);
    connect(autoButton, &QPushButton::clicked, this, &AcrBasicPanel::autoTone);
    connect(defaultButton, &QPushButton::clicked, this, &AcrBasicPanel::resetBasic);

    addSlider(column, acr::Exposure, tr("Exposure"), -5.0, 5.0, 2, 0, kToneRamp);
    addSlider(column, acr::Contrast, tr("Contrast"), -100.0, 100.0, 0, 0, kContrastRamp)
        ->setDashedEnd(true);
    addSlider(column, acr::Highlights, tr("Highlights"), -100.0, 100.0, 0, 0, kBrightRamp);
    addSlider(column, acr::Shadows, tr("Shadows"), -100.0, 100.0, 0, 0, kToneRamp);
    addSlider(column, acr::Whites, tr("Whites"), -100.0, 100.0, 0, 0, kBrightRamp);
    addSlider(column, acr::Blacks, tr("Blacks"), -100.0, 100.0, 0, 0, kToneRamp);

    addSeparator(column);

    addSlider(column, "PkTx", tr("Texture"), -100, 100, 0, 0, kToneRamp);
    addSlider(column, acr::Clarity, tr("Clarity"), -100.0, 100.0, 0, 0, kContrastRamp)
        ->setDashedEnd(true);
    addSlider(column, acr::Dehaze, tr("Dehaze"), -100, 100, 0, 0, kToneRamp);
    addSlider(column, acr::Vibrance, tr("Vibrance"), -100.0, 100.0, 0, 0, kSpectrumRamp);
    addSlider(column, acr::Saturation, tr("Saturation"), -100.0, 100.0, 0, 0, kSpectrumRamp);
    for (AcrSlider* slider : findChildren<AcrSlider*>()) {
        slider->setValueFill(false);
    }
    column->addStretch(1);
    reloadFromSettings();
}

void AcrBasicPanel::resetBasic()
{
    for (const auto& key : settingKeys_)
        settings_->remove(key);
    const BasicKey keys[11] = {
        {acr::Temp, false},     {acr::Tint, false},       {acr::Exposure, true},
        {acr::Contrast, false}, {acr::Highlights, false}, {acr::Shadows, false},
        {acr::Whites, false},   {acr::Blacks, false},     {acr::Clarity, false},
        {acr::Vibrance, false}, {acr::Saturation, false},
    };
    settings_->remove(acr::WBal);
    // A raw source's white balance resets to the as-shot values, not 0.
    for (const BasicKey& entry : keys) {
        int value = 0;
        if (asShot_ && entry.key == acr::Temp) {
            value = asShot_->temperature;
        } else if (asShot_ && entry.key == acr::Tint) {
            value = asShot_->tint;
        }
        if (entry.isDouble) {
            settings_->setDouble(entry.key, value);
        } else {
            settings_->setInt(entry.key, value);
        }
    }
    reloadFromSettings();
    emit changed();
}

void AcrBasicPanel::setAsShot(AcrAsShot shot, bool rendered)
{
    asShot_ = shot;
    auto* temp = findChild<AcrSlider*>(QString::fromLatin1(acr::Temp));
    auto* tint = findChild<AcrSlider*>(QString::fromLatin1(acr::Tint));
    if (rendered_ != rendered) {
        rendered_ = rendered;
        auto* combo = balance_->findChild<QComboBox*>();
        const QSignalBlocker block(combo);
        combo->clear();
        for (const auto& item : lighting_)
            if (!rendered || item.code == "AsSh" || item.code == "Auto" || item.code == "Cst ")
                combo->addItem(item.label);
        auto* profiles = profile_->findChild<QComboBox*>();
        const QSignalBlocker profileBlock(profiles);
        profiles->clear();
        profiles->addItems(looks(!rendered).keys());
        temp->setRange(rendered ? -100 : 2000, rendered ? 100 : 50000);
        temp->setReciprocalScale(!rendered);
        tint->setRange(rendered ? -100 : -150, rendered ? 100 : 150);
    }
    temp->setDefaultValue(rendered ? 0 : shot.temperature);
    tint->setDefaultValue(rendered ? 0 : shot.tint);
    reloadFromSettings();
}

void AcrBasicPanel::applyBalance()
{
    const QByteArray mode = settings_->raw(acr::WBal);
    if (mode == "Cst ")
        return;
    const bool native = asShot_ && !rendered_;
    int temp = native ? asShot_->temperature : 0;
    int tint = native ? asShot_->tint : 0;
    if (mode == "Auto" && !source_.isNull()) {
        double r = 0, g = 0, b = 0;
        for (int y = 0; y < source_.height(); ++y)
            for (int x = 0; x < source_.width(); ++x) {
                const QRgb c = source_.pixel(x, y);
                r += qRed(c);
                g += qGreen(c);
                b += qBlue(c);
            }
        temp += qRound((b - r) / qMax(1.0, r + b) * (native ? 4000 : 100));
        tint += qRound((2 * g - r - b) / qMax(1.0, 2 * g + r + b) * 100);
    } else if (native) {
        static const QMap<QByteArray, AcrAsShot> presets = {
            {"Dayl", {5500, 10}}, {"Clou", {6500, 10}}, {"Shad", {7500, 10}},
            {"Tung", {2850, 0}},  {"Fluo", {3800, 21}}, {"Flsh", {6000, 10}}};
        const auto selected = presets.value(mode, *asShot_);
        temp = selected.temperature;
        tint = selected.tint;
    }
    if (rendered_) temp = storedTemperature(temp);
    settings_->setInt(acr::Temp, asShot_ ? qBound(2000, temp, 50000) : qBound(-100, temp, 100));
    settings_->setInt(acr::Tint, native ? qBound(-150, tint, 150) : qBound(-100, tint, 100));
    reloadFromSettings();
}

void AcrBasicPanel::autoTone()
{
    int bins[256] = {};
    int count = 0;
    for (int y = 0; y < source_.height(); ++y)
        for (int x = 0; x < source_.width(); ++x) {
            const QRgb c = source_.pixel(x, y);
            if (qAlpha(c)) {
                ++bins[qGray(c)];
                ++count;
            }
        }
    if (!count)
        return;
    const auto quantile = [&](int percentile) {
        int sum = 0;
        for (int i = 0; i < 256; ++i) {
            sum += bins[i];
            if (sum * 100 >= count * percentile)
                return i;
        }
        return 255;
    };
    const int black = quantile(2), white = quantile(98), middle = quantile(50);
    settings_->setDouble(
        acr::Exposure, qBound(-5., std::round(100 * std::log2(118. / qMax(4, middle))) / 100, 5.));
    settings_->setInt(acr::Contrast, qBound(-30, (190 - white + black) / 4, 30));
    settings_->setInt(acr::Shadows, qBound(0, (90 - quantile(25)) / 2, 45));
    settings_->setInt(acr::Highlights, qBound(-45, (165 - quantile(75)) / 2, 0));
    settings_->setInt(acr::Whites, qBound(-30, (240 - white) / 2, 30));
    settings_->setInt(acr::Blacks, qBound(-30, (10 - black) / 2, 30));
    reloadFromSettings();
    emit changed();
}

void AcrBasicPanel::reloadFromSettings()
{
    const auto name =
        settings_->textValue(acr::CameraProfile, QStringLiteral("Embedded")).remove(QChar::Null);
    auto* combo = profile_->findChild<QComboBox*>();
    const QSignalBlocker block(combo);
    if (combo->findText(name) < 0)
        combo->addItem(name);
    AcrPanel::reloadFromSettings();
    if (rendered_) {
        const double kelvin = settings_->doubleValue(acr::Temp, 6500);
        auto* slider = findChild<AcrSlider*>(QString::fromLatin1(acr::Temp));
        slider->setValue((kelvin - 6500) / (kelvin < 6500 ? 45 : 435));
        const auto mode = settings_->raw(acr::WBal);
        if (!mode.isEmpty() && mode != "AsSh" && mode != "Auto")
            balance_->reloadFromStored("Cst ");
    }
    const bool active = name != "Embedded" && !settings_->raw("PkPR").isEmpty();
    findChild<AcrSlider*>(QStringLiteral("PkPA"))->setEnabled(active);
    profile_->setToolTip(active || name == "Embedded"
                             ? tr("Pictura local RGB profile")
                             : tr("Missing profile coefficients. Embedded color is used."));
}

bool AcrBasicPanel::importProfile(const QString& path)
{
    QFile file(path);
    if (!file.open(QIODevice::ReadOnly) || file.size() > 65536)
        return false;
    const auto obj = QJsonDocument::fromJson(file.read(65537)).object();
    const auto name = obj.value("name").toString().trimmed();
    const auto rgb = obj.value("rgb").toArray();
    if (obj.value("version").toInt() != 1 || name.isEmpty() || name.size() > 80 ||
        name.contains(QChar::Null) || name.startsWith("Pictura ") || name == "Embedded" ||
        rgb.size() != 3)
        return false;
    for (auto value : rgb)
        if (value.toInt(-1) < 0 || value.toInt() > 200)
            return false;
    auto prefs = rawPreferences();
    auto custom = prefs.value(QStringLiteral("Raw/Looks")).toMap();
    custom.insert(name, rgb.toVariantList());
    prefs.setValue(QStringLiteral("Raw/Looks"), custom);
    settings_->setText(acr::CameraProfile, name);
    setGains(*settings_, {rgb.at(0).toInt(), rgb.at(1).toInt(), rgb.at(2).toInt()});
    reloadFromSettings();
    emit changed();
    return true;
}

void AcrBasicPanel::browseProfiles()
{
    QMenu menu(this);
    auto prefs = rawPreferences();
    const auto key = QStringLiteral("Raw/LookFavorites");
    auto favorites = prefs.value(key).toStringList();
    const auto all = looks(asShot_.has_value() && !rendered_);
    for (bool favorite : {true, false}) {
        menu.addSection(favorite ? tr("Favorites") : tr("Pictura looks"));
        for (auto it = all.cbegin(); it != all.cend(); ++it) {
            if (favorites.contains(it.key()) != favorite)
                continue;
            auto sample = source_.scaled(80, 60, Qt::KeepAspectRatio, Qt::SmoothTransformation)
                              .convertToFormat(QImage::Format_RGB32);
            const auto gain = it.value();
            for (int y = 0; y < sample.height(); ++y)
                for (int x = 0; x < sample.width(); ++x) {
                    auto c = sample.pixel(x, y);
                    sample.setPixel(x, y,
                                    qRgb(qMin(255, qRed(c) * gain[0] / 100),
                                         qMin(255, qGreen(c) * gain[1] / 100),
                                         qMin(255, qBlue(c) * gain[2] / 100)));
                }
            auto* action = menu.addAction(QIcon(QPixmap::fromImage(sample)), it.key());
            connect(action, &QAction::triggered, this, [this, name = it.key(), gain] {
                settings_->setText(acr::CameraProfile, name);
                setGains(*settings_, gain);
                reloadFromSettings();
                emit changed();
            });
        }
    }
    menu.addSeparator();
    const auto current = profile_->value();
    auto* favorite = menu.addAction(favorites.contains(current) ? tr("Remove current favorite")
                                                                : tr("Favorite current profile"));
    auto* load = menu.addAction(tr("Import Pictura RGB profile…"));
    auto* chosen = menu.exec(QCursor::pos());
    if (chosen == favorite) {
        if (!favorites.removeAll(current))
            favorites.append(current);
        prefs.setValue(key, favorites);
    } else if (chosen == load) {
        const auto path = QFileDialog::getOpenFileName(this, tr("Import RGB profile"), {},
                                                       tr("Pictura RGB profile (*.json)"));
        if (!path.isEmpty() && !importProfile(path))
            QMessageBox::warning(this, tr("Unsupported profile"),
                                 tr("Use Pictura JSON version 1 with a name and three rgb "
                                    "percentages from 0 to 200."));
    }
}

} // namespace pictura

#include "moc_acr_panels.cpp"
