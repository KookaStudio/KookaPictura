#pragma once

#include <QtCore/QByteArray>
#include <QtCore/QJsonObject>
#include <QtWidgets/QDialog>

#include <array>
#include <optional>

class QCheckBox;
class QComboBox;
class QLabel;
class QLineEdit;
class QPushButton;
class QWidget;

namespace pictura {

class DuotoneOptionsDialog : public QDialog {
    Q_OBJECT

public:
    explicit DuotoneOptionsDialog(const QString& initialSettings, QWidget* parent = nullptr);

    QJsonObject settings() const;
    QString settingsJson() const;
    QByteArray encodedSettings() const;
    bool preview() const;
    bool loadPreset(const QString& path);
    bool savePreset(const QString& path) const;

    void accept() override;

signals:
    void optionsChanged();

private:
    void applySettings(const QJsonObject& settings);
    void updateInkRows();
    void showCurve(int ink);
    void showOverprints();
    QJsonObject defaultOverprint(int mask) const;
    QJsonObject overprintColor(int mask) const;

    QComboBox* type_ = nullptr;
    QCheckBox* preview_ = nullptr;
    QPushButton* overprintButton_ = nullptr;
    QLabel* status_ = nullptr;
    std::array<QWidget*, 4> rows_{};
    std::array<QLineEdit*, 4> names_{};
    std::array<QPushButton*, 4> colors_{};
    std::array<QJsonObject, 4> inks_;
    std::array<std::optional<QJsonObject>, 16> overprints_;
    int version_ = 1;
    int dotGain_ = 20;
};

} // namespace pictura
