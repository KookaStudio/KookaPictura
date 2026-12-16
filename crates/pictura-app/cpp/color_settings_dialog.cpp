#include "color_settings_dialog.h"

#include <QtCore/QDir>
#include <QtWidgets/QCheckBox>
#include <QtWidgets/QComboBox>
#include <QtWidgets/QDialogButtonBox>
#include <QtWidgets/QDoubleSpinBox>
#include <QtWidgets/QFormLayout>
#include <QtWidgets/QGroupBox>
#include <QtWidgets/QHBoxLayout>
#include <QtWidgets/QLabel>
#include <QtWidgets/QMessageBox>
#include <QtWidgets/QPushButton>
#include <QtWidgets/QVBoxLayout>

#include "api/engine_bridge.h"
#include "dialogs.h"

namespace pictura {

namespace {

constexpr int kPreserve = 0;
constexpr int kConvert = 1;
constexpr int kOff = 2;

constexpr int kSpaceRgb = 0;
constexpr int kSpaceCmyk = 1;
constexpr int kSpaceGray = 2;
constexpr int kSpaceSpot = 3;

void selectData(QComboBox* combo, int data) {
    const int index = combo->findData(data);
    combo->setCurrentIndex(index >= 0 ? index : 0);
}

void selectId(QComboBox* combo, const QString& id) {
    const int index = combo->findData(id);
    combo->setCurrentIndex(index >= 0 ? index : 0);
}

QStringList itemTexts(const QComboBox* combo) {
    QStringList out;
    for (int i = 0; i < combo->count(); ++i) {
        out.append(combo->itemText(i));
    }
    return out;
}

QString csfFolder() {
    QString base = qEnvironmentVariable("XDG_CONFIG_HOME");
    if (base.isEmpty()) {
        base = QDir::homePath() + QStringLiteral("/.config");
    }
    const QString folder = base + QStringLiteral("/kooka-pictura/color-settings");
    QDir().mkpath(folder);
    return folder;
}

} // namespace

ColorSettingsDialog::ColorSettingsDialog(const ColorSettingsValues& values, QWidget* parent)
    : QDialog(parent)
{
    buildUi(values);
}

ColorSettingsDialog::ColorSettingsDialog(int currentPolicy, QWidget* parent)
    : QDialog(parent)
{
    ColorSettingsValues values;
    values.rgbPolicy = currentPolicy;
    buildUi(values);
}

void ColorSettingsDialog::fillProfileCombo(QComboBox* combo, int space, const QString& selected)
{
    combo->clear();
    bool found = false;
    for (const ColorProfileRow& row : color_profile_choices(space, false)) {
        combo->addItem(row.name, row.id);
        found = found || row.id == selected;
    }
    if (found) {
        selectId(combo, selected);
    } else {
        ensureProfileSelected(combo, space, selected);
    }
}

void ColorSettingsDialog::ensureProfileSelected(QComboBox* combo, int space, const QString& id)
{
    if (combo->findData(id) < 0) {
        QString name;
        for (const ColorProfileRow& row : color_profile_choices(space, true)) {
            if (row.id == id) {
                name = row.name;
                break;
            }
        }
        if (name.isEmpty()) {
            name = color_profile_name(id);
        }
        combo->addItem(name.isEmpty() ? id : name, id);
    }
    selectId(combo, id);
}

void ColorSettingsDialog::revealInstalledProfiles()
{
    for (const ColorProfileRow& row : color_profile_choices(-1, true)) {
        if (!row.installed) {
            continue;
        }
        QComboBox* combo = row.space == kSpaceCmyk ? cmykSpace_
            : row.space == kSpaceGray      ? graySpace_
            : row.space == kSpaceSpot      ? spotSpace_
                                           : nullptr;
        if (combo && combo->findData(row.id) < 0) {
            combo->addItem(row.name, row.id);
        }
    }
}

void ColorSettingsDialog::buildUi(const ColorSettingsValues& values)
{
    setObjectName(QStringLiteral("colorSettingsDialog"));
    setWindowTitle(tr("Color Settings"));

    auto* spaces = new QGroupBox(tr("Working Spaces"), this);
    auto* spacesForm = new QFormLayout(spaces);
    workingSpace_ = new QLabel(QStringLiteral("sRGB IEC61966-2.1"), spaces);
    workingSpace_->setObjectName(QStringLiteral("colorSettingsWorkingSpace"));
    spacesForm->addRow(tr("RGB:"), workingSpace_);
    cmykSpace_ = new QComboBox(spaces);
    cmykSpace_->setObjectName(QStringLiteral("colorSettingsCmykSpace"));
    fillProfileCombo(cmykSpace_, kSpaceCmyk, values.workingCmyk);
    spacesForm->addRow(tr("CMYK:"), cmykSpace_);
    graySpace_ = new QComboBox(spaces);
    graySpace_->setObjectName(QStringLiteral("colorSettingsGraySpace"));
    fillProfileCombo(graySpace_, kSpaceGray, values.workingGray);
    spacesForm->addRow(tr("Gray:"), graySpace_);
    spotSpace_ = new QComboBox(spaces);
    spotSpace_->setObjectName(QStringLiteral("colorSettingsSpotSpace"));
    fillProfileCombo(spotSpace_, kSpaceSpot, values.workingSpot);
    spacesForm->addRow(tr("Spot:"), spotSpace_);

    auto* policies = new QGroupBox(tr("Color Management Policies"), this);
    auto* policyForm = new QFormLayout(policies);
    rgbPolicy_ = new QComboBox(policies);
    rgbPolicy_->setObjectName(QStringLiteral("colorSettingsPolicy"));
    rgbPolicy_->addItem(tr("Off"), kOff);
    rgbPolicy_->addItem(tr("Preserve Embedded Profiles"), kPreserve);
    rgbPolicy_->addItem(tr("Convert to Working RGB"), kConvert);
    selectData(rgbPolicy_, values.rgbPolicy);
    policyForm->addRow(tr("RGB:"), rgbPolicy_);
    cmykPolicy_ = new QComboBox(policies);
    cmykPolicy_->setObjectName(QStringLiteral("colorSettingsCmykPolicy"));
    cmykPolicy_->addItem(tr("Off"), kOff);
    cmykPolicy_->addItem(tr("Preserve Embedded Profiles"), kPreserve);
    cmykPolicy_->addItem(tr("Convert to Working CMYK"), kConvert);
    selectData(cmykPolicy_, values.cmykPolicy);
    policyForm->addRow(tr("CMYK:"), cmykPolicy_);
    grayPolicy_ = new QComboBox(policies);
    grayPolicy_->setObjectName(QStringLiteral("colorSettingsGrayPolicy"));
    grayPolicy_->addItem(tr("Off"), kOff);
    grayPolicy_->addItem(tr("Preserve Embedded Profiles"), kPreserve);
    grayPolicy_->addItem(tr("Convert to Working Gray"), kConvert);
    selectData(grayPolicy_, values.grayPolicy);
    policyForm->addRow(tr("Gray:"), grayPolicy_);
    askMismatch_ = new QCheckBox(tr("Profile Mismatches: Ask When Opening"), policies);
    askMismatch_->setObjectName(QStringLiteral("colorSettingsAskMismatch"));
    askMismatch_->setChecked(values.askMismatchOpen);
    policyForm->addRow(QString(), askMismatch_);
    askMissing_ = new QCheckBox(tr("Missing Profiles: Ask When Opening"), policies);
    askMissing_->setObjectName(QStringLiteral("colorSettingsAskMissing"));
    askMissing_->setChecked(values.askMissingOpen);
    policyForm->addRow(QString(), askMissing_);

    auto* options = new QGroupBox(tr("Conversion Options"), this);
    auto* optionsForm = new QFormLayout(options);
    optionsForm->addRow(tr("Engine:"), new QLabel(QStringLiteral("Little CMS 2"), options));
    intent_ = new QComboBox(options);
    intent_->setObjectName(QStringLiteral("colorSettingsIntent"));
    intent_->addItem(tr("Perceptual"), 0);
    intent_->addItem(tr("Relative Colorimetric"), 1);
    intent_->addItem(tr("Saturation"), 2);
    intent_->addItem(tr("Absolute Colorimetric"), 3);
    selectData(intent_, values.renderIntent);
    optionsForm->addRow(tr("Intent:"), intent_);
    bpc_ = new QCheckBox(tr("Use Black Point Compensation"), options);
    bpc_->setObjectName(QStringLiteral("colorSettingsBpc"));
    bpc_->setChecked(values.blackPointCompensation);
    optionsForm->addRow(QString(), bpc_);
    dither_ = new QCheckBox(tr("Use Dither"), options);
    dither_->setObjectName(QStringLiteral("colorSettingsDither"));
    dither_->setChecked(values.useDither);
    optionsForm->addRow(QString(), dither_);

    advanced_ = new QGroupBox(tr("Advanced Controls"), this);
    advanced_->setObjectName(QStringLiteral("colorSettingsAdvanced"));
    blendTextGamma_ = new QCheckBox(tr("Blend Text Colors Using Gamma:"), advanced_);
    blendTextGamma_->setObjectName(QStringLiteral("colorSettingsBlendTextGamma"));
    textGammaValue_ = new QDoubleSpinBox(advanced_);
    textGammaValue_->setObjectName(QStringLiteral("colorSettingsTextGamma"));
    textGammaValue_->setRange(1.0, 2.2);
    textGammaValue_->setDecimals(2);
    textGammaValue_->setSingleStep(0.01);
    connect(blendTextGamma_, &QCheckBox::toggled, textGammaValue_, &QWidget::setEnabled);
    auto* gammaRow = new QHBoxLayout(advanced_);
    gammaRow->addWidget(blendTextGamma_);
    gammaRow->addWidget(textGammaValue_);
    gammaRow->addStretch();
    setTextGamma(values.textGammaEnabled, values.textGamma);
    advanced_->hide();

    auto* buttons = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel, this);
    loadButton_ = buttons->addButton(tr("Load..."), QDialogButtonBox::ActionRole);
    loadButton_->setObjectName(QStringLiteral("colorSettingsLoad"));
    saveButton_ = buttons->addButton(tr("Save..."), QDialogButtonBox::ActionRole);
    saveButton_->setObjectName(QStringLiteral("colorSettingsSave"));
    moreOptions_ = buttons->addButton(tr("More Options"), QDialogButtonBox::ActionRole);
    moreOptions_->setObjectName(QStringLiteral("colorSettingsMoreOptions"));
    connect(moreOptions_, &QPushButton::clicked, this, [this]() {
        const bool show = advanced_->isHidden();
        advanced_->setVisible(show);
        if (show) {
            revealInstalledProfiles();
        }
        moreOptions_->setText(show ? tr("Fewer Options") : tr("More Options"));
        adjustSize();
    });
    connect(loadButton_, &QPushButton::clicked, this, [this]() {
        const QString path = getOpenFileName(this, tr("Load Color Settings"), csfFolder(),
                                             {tr("Color Settings (*.csf)")});
        if (path.isEmpty()) {
            return;
        }
        QString error;
        QStringList unsupported;
        if (!loadCsfFile(path, &error, &unsupported)) {
            QMessageBox::warning(this, tr("Color Settings"), error);
            return;
        }
        if (!unsupported.isEmpty()) {
            QMessageBox::warning(
                this, tr("Color Settings"),
                tr("Some fields in the Color Settings file were not supported: %1")
                    .arg(unsupported.join(QStringLiteral(", "))));
        }
    });
    connect(saveButton_, &QPushButton::clicked, this, [this]() {
        QString path = getSaveFileName(this, tr("Save Color Settings"), csfFolder(),
                                       {tr("Color Settings (*.csf)")}, nullptr);
        if (path.isEmpty()) {
            return;
        }
        if (!path.endsWith(QStringLiteral(".csf"), Qt::CaseInsensitive)) {
            path += QStringLiteral(".csf");
        }
        QString error;
        if (!saveCsfFile(path, &error)) {
            QMessageBox::warning(this, tr("Color Settings"), error);
        }
    });
    connect(buttons, &QDialogButtonBox::accepted, this, &ColorSettingsDialog::accept);
    connect(buttons, &QDialogButtonBox::rejected, this, &ColorSettingsDialog::reject);

    auto* outer = new QVBoxLayout(this);
    outer->addWidget(spaces);
    outer->addWidget(policies);
    outer->addWidget(options);
    outer->addWidget(advanced_);
    outer->addWidget(buttons);
    rgbPolicy_->setFocus();
}

ColorSettingsValues ColorSettingsDialog::values() const
{
    ColorSettingsValues values;
    values.rgbPolicy = rgbPolicy_->currentData().toInt();
    values.cmykPolicy = cmykPolicy_->currentData().toInt();
    values.grayPolicy = grayPolicy_->currentData().toInt();
    values.workingCmyk = cmykSpace_->currentData().toString();
    values.workingGray = graySpace_->currentData().toString();
    values.workingSpot = spotSpace_->currentData().toString();
    values.renderIntent = intent_->currentData().toInt();
    values.blackPointCompensation = bpc_->isChecked();
    values.useDither = dither_->isChecked();
    values.askMismatchOpen = askMismatch_->isChecked();
    values.askMissingOpen = askMissing_->isChecked();
    values.textGammaEnabled = blendTextGamma_->isChecked();
    values.textGamma = textGammaValue_->value();
    return values;
}

int ColorSettingsDialog::policyCode() const
{
    return rgbPolicy_->currentData().toInt();
}

int ColorSettingsDialog::cmykPolicyCode() const
{
    return cmykPolicy_->currentData().toInt();
}

int ColorSettingsDialog::grayPolicyCode() const
{
    return grayPolicy_->currentData().toInt();
}

QString ColorSettingsDialog::workingCmykProfile() const
{
    return cmykSpace_->currentData().toString();
}

QString ColorSettingsDialog::workingGrayProfile() const
{
    return graySpace_->currentData().toString();
}

QString ColorSettingsDialog::workingSpotProfile() const
{
    return spotSpace_->currentData().toString();
}

int ColorSettingsDialog::renderIntent() const
{
    return intent_->currentData().toInt();
}

bool ColorSettingsDialog::blackPointCompensation() const
{
    return bpc_->isChecked();
}

bool ColorSettingsDialog::useDither() const
{
    return dither_->isChecked();
}

bool ColorSettingsDialog::askMismatchOpen() const
{
    return askMismatch_->isChecked();
}

bool ColorSettingsDialog::askMissingOpen() const
{
    return askMissing_->isChecked();
}

void ColorSettingsDialog::setTextGamma(bool enabled, double gamma)
{
    blendTextGamma_->setChecked(enabled);
    textGammaValue_->setValue(gamma);
    textGammaValue_->setEnabled(enabled);
}

bool ColorSettingsDialog::textGammaEnabled() const
{
    return blendTextGamma_->isChecked();
}

double ColorSettingsDialog::textGamma() const
{
    return textGammaValue_->value();
}

bool ColorSettingsDialog::saveCsfFile(const QString& path, QString* error)
{
    const ColorSettingsValues out = values();
    ColorSettingsCsf csf{};
    csf.rgb_profile = QStringLiteral("builtin:srgb");
    csf.cmyk_profile = out.workingCmyk;
    csf.gray_profile = out.workingGray;
    csf.spot_profile = out.workingSpot;
    csf.rgb_policy = out.rgbPolicy;
    csf.cmyk_policy = out.cmykPolicy;
    csf.gray_policy = out.grayPolicy;
    csf.render_intent = out.renderIntent;
    csf.bpc = out.blackPointCompensation;
    csf.dither = out.useDither;
    csf.ask_mismatch_open = out.askMismatchOpen;
    csf.ask_missing_open = out.askMissingOpen;
    csf.text_gamma_enabled = out.textGammaEnabled;
    csf.text_gamma = out.textGamma;
    const QString failure = color_settings_csf_save(path, csf);
    if (!failure.isEmpty()) {
        if (error) {
            *error = failure;
        }
        return false;
    }
    if (error) {
        error->clear();
    }
    return true;
}

bool ColorSettingsDialog::loadCsfFile(const QString& path, QString* error, QStringList* unsupported)
{
    const ColorSettingsCsf csf = color_settings_csf_load(path);
    if (!csf.error.isEmpty()) {
        if (error) {
            *error = csf.error;
        }
        return false;
    }
    selectData(rgbPolicy_, csf.rgb_policy);
    selectData(cmykPolicy_, csf.cmyk_policy);
    selectData(grayPolicy_, csf.gray_policy);
    ensureProfileSelected(cmykSpace_, kSpaceCmyk, csf.cmyk_profile);
    ensureProfileSelected(graySpace_, kSpaceGray, csf.gray_profile);
    ensureProfileSelected(spotSpace_, kSpaceSpot, csf.spot_profile);
    selectData(intent_, csf.render_intent);
    bpc_->setChecked(csf.bpc);
    dither_->setChecked(csf.dither);
    askMismatch_->setChecked(csf.ask_mismatch_open);
    askMissing_->setChecked(csf.ask_missing_open);
    setTextGamma(csf.text_gamma_enabled, csf.text_gamma);
    if (unsupported) {
        *unsupported = csf.unsupported;
    }
    if (error) {
        error->clear();
    }
    return true;
}

QStringList ColorSettingsDialog::policyChoicesForTest() const
{
    return itemTexts(rgbPolicy_);
}

QStringList ColorSettingsDialog::cmykPolicyChoicesForTest() const
{
    return itemTexts(cmykPolicy_);
}

QStringList ColorSettingsDialog::grayPolicyChoicesForTest() const
{
    return itemTexts(grayPolicy_);
}

QStringList ColorSettingsDialog::intentChoicesForTest() const
{
    return itemTexts(intent_);
}

QStringList ColorSettingsDialog::cmykSpaceChoicesForTest() const
{
    return itemTexts(cmykSpace_);
}

QStringList ColorSettingsDialog::graySpaceChoicesForTest() const
{
    return itemTexts(graySpace_);
}

QStringList ColorSettingsDialog::spotSpaceChoicesForTest() const
{
    return itemTexts(spotSpace_);
}

QString ColorSettingsDialog::workingSpaceForTest() const
{
    return workingSpace_->text();
}

QString ColorSettingsDialog::cmykSpaceForTest() const
{
    return cmykSpace_->currentText();
}

QString ColorSettingsDialog::graySpaceForTest() const
{
    return graySpace_->currentText();
}

QString ColorSettingsDialog::spotSpaceForTest() const
{
    return spotSpace_->currentText();
}

void ColorSettingsDialog::setPolicyForTest(int index)
{
    if (index >= 0 && index < rgbPolicy_->count()) {
        rgbPolicy_->setCurrentIndex(index);
    }
}

void ColorSettingsDialog::setCmykPolicyForTest(int index)
{
    if (index >= 0 && index < cmykPolicy_->count()) {
        cmykPolicy_->setCurrentIndex(index);
    }
}

void ColorSettingsDialog::setGrayPolicyForTest(int index)
{
    if (index >= 0 && index < grayPolicy_->count()) {
        grayPolicy_->setCurrentIndex(index);
    }
}

void ColorSettingsDialog::setIntentForTest(int code)
{
    selectData(intent_, code);
}

void ColorSettingsDialog::setAskMismatchForTest(bool on)
{
    askMismatch_->setChecked(on);
}

void ColorSettingsDialog::setAskMissingForTest(bool on)
{
    askMissing_->setChecked(on);
}

void ColorSettingsDialog::setWorkingProfileForTest(int space, const QString& id)
{
    if (space == kSpaceCmyk) {
        ensureProfileSelected(cmykSpace_, kSpaceCmyk, id);
    } else if (space == kSpaceGray) {
        ensureProfileSelected(graySpace_, kSpaceGray, id);
    } else if (space == kSpaceSpot) {
        ensureProfileSelected(spotSpace_, kSpaceSpot, id);
    } else if (space == kSpaceRgb) {
        workingSpace_->setText(id);
    }
}

} // namespace pictura

#include "moc_color_settings_dialog.cpp"
