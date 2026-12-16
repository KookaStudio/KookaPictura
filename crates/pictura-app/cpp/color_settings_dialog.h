#pragma once

#include <QtCore/QString>
#include <QtCore/QStringList>
#include <QtWidgets/QDialog>

class QCheckBox;
class QComboBox;
class QDoubleSpinBox;
class QGroupBox;
class QLabel;
class QPushButton;

namespace pictura {

/// The Color Settings values the frame persists in `SessionState`.
struct ColorSettingsValues {
    int rgbPolicy = 0;              // 0 Preserve, 1 Convert, 2 Off
    int cmykPolicy = 0;             // 0 Preserve, 1 Convert, 2 Off
    int grayPolicy = 0;             // 0 Preserve, 1 Convert, 2 Off
    QString workingCmyk = QStringLiteral("builtin:coated-cmyk");
    QString workingGray = QStringLiteral("builtin:gray-gamma-2.2");
    QString workingSpot = QStringLiteral("builtin:dot-gain-20");
    int renderIntent = 1;           // 0 Perceptual, 1 Relative, 2 Saturation, 3 Absolute
    bool blackPointCompensation = true;
    bool useDither = true;
    bool askMismatchOpen = false;
    bool askMissingOpen = false;
    bool textGammaEnabled = true;
    double textGamma = 1.45;
};

// The Color Settings dialog: fixed sRGB RGB working space, CMYK/Gray/Spot
// working-space pickers (with installed-profile discovery behind More
// Options), RGB/CMYK/Gray incoming policies, warning asks, conversion options,
// the Advanced Controls text gamma, and .csf Save/Load.
class ColorSettingsDialog : public QDialog {
    Q_OBJECT

public:
    explicit ColorSettingsDialog(const ColorSettingsValues& values,
                                 QWidget* parent = nullptr);
    explicit ColorSettingsDialog(int currentPolicy, QWidget* parent = nullptr);

    ColorSettingsValues values() const;

    int policyCode() const;
    int cmykPolicyCode() const;
    int grayPolicyCode() const;
    QString workingCmykProfile() const;
    QString workingGrayProfile() const;
    QString workingSpotProfile() const;
    int renderIntent() const;
    bool blackPointCompensation() const;
    bool useDither() const;
    bool askMismatchOpen() const;
    bool askMissingOpen() const;

    void setTextGamma(bool enabled, double gamma);
    bool textGammaEnabled() const;
    double textGamma() const;

    bool saveCsfFile(const QString& path, QString* error = nullptr);
    bool loadCsfFile(const QString& path, QString* error = nullptr,
                     QStringList* unsupported = nullptr);

    // Test hooks.
    QStringList policyChoicesForTest() const;
    QStringList cmykPolicyChoicesForTest() const;
    QStringList grayPolicyChoicesForTest() const;
    QStringList intentChoicesForTest() const;
    QStringList cmykSpaceChoicesForTest() const;
    QStringList graySpaceChoicesForTest() const;
    QStringList spotSpaceChoicesForTest() const;
    QString workingSpaceForTest() const;
    QString cmykSpaceForTest() const;
    QString graySpaceForTest() const;
    QString spotSpaceForTest() const;
    void setPolicyForTest(int index);
    void setCmykPolicyForTest(int index);
    void setGrayPolicyForTest(int index);
    void setIntentForTest(int code);
    void setAskMismatchForTest(bool on);
    void setAskMissingForTest(bool on);
    void setWorkingProfileForTest(int space, const QString& id);

private:
    void buildUi(const ColorSettingsValues& values);
    void fillProfileCombo(QComboBox* combo, int space, const QString& selected);
    void ensureProfileSelected(QComboBox* combo, int space, const QString& id);
    void revealInstalledProfiles();

    QComboBox* rgbPolicy_ = nullptr;
    QComboBox* cmykPolicy_ = nullptr;
    QComboBox* grayPolicy_ = nullptr;
    QComboBox* cmykSpace_ = nullptr;
    QComboBox* graySpace_ = nullptr;
    QComboBox* spotSpace_ = nullptr;
    QComboBox* intent_ = nullptr;
    QLabel* workingSpace_ = nullptr;
    QCheckBox* bpc_ = nullptr;
    QCheckBox* dither_ = nullptr;
    QCheckBox* askMismatch_ = nullptr;
    QCheckBox* askMissing_ = nullptr;
    QPushButton* moreOptions_ = nullptr;
    QPushButton* saveButton_ = nullptr;
    QPushButton* loadButton_ = nullptr;
    QGroupBox* advanced_ = nullptr;
    QCheckBox* blendTextGamma_ = nullptr;
    QDoubleSpinBox* textGammaValue_ = nullptr;
};

} // namespace pictura
