#pragma once

// Shared ACR panel controls: Photoshop-style adjustment sliders (a name and a
// value field over a house-pointer track), range sliders, dropdowns,
// checkboxes, section separators, and the panel base. Every panel gets the
// shared `AcrSettings` map and emits `changed()` when a control moves.

#include <QtCore/QByteArray>
#include <QtCore/QList>
#include <QtCore/QMap>
#include <QtCore/QString>
#include <QtGui/QColor>
#include <QtWidgets/QDoubleSpinBox>
#include <QtWidgets/QWidget>

class QCheckBox;
class QComboBox;
class QEvent;
class QLabel;
class QLineEdit;
class QMouseEvent;
class QPaintEvent;
class QVBoxLayout;

namespace pictura {

class AcrSettings;

// A dropdown item whose stored value is a 4-byte enum code but whose label is
// human text (e.g. `WBal`).
struct AcrEnumItem {
    QString label;
    QByteArray code;
};

// Select all of `edit` on a click; a drag still selects part of it.
void acrSelectValueOnClick(QLineEdit* edit);

// The dialog's numeric field: a click selects the value, and a range that
// reaches below zero shows `+` on positive values.
class AcrValueField : public QDoubleSpinBox {
public:
    explicit AcrValueField(QWidget* parent = nullptr);

protected:
    QString textFromValue(double value) const override;
};

// The ACR slider: a name and a value on one line over a track. The track may
// carry a colour ramp, and fills from its neutral value to the pointer; the
// pointer is house-shaped. A click or drag on the track jumps to that value,
// and dragging the name scrubs the value. Either
// one also focuses the field with its value selected.
class AcrSlider : public QWidget {
    Q_OBJECT

public:
    AcrSlider(const QString& label, double minimum, double maximum, double value,
              int decimals = 0, QWidget* parent = nullptr);

    double value() const;
    void setValue(double value);
    void setRamp(const QList<QColor>& stops);
    QList<QColor> rampForTest() const { return ramp_; }
    // Fade alternating dashes in across the groove.
    void setDashedEnd(bool dashed);
    // Whether the accent colour fills from the neutral value to the pointer.
    void setValueFill(bool fill);
    // Place the handle linearly in 1/value (mired for a colour temperature),
    // so a wide kelvin range keeps daylight off the end of the track. Needs a
    // positive minimum.
    void setReciprocalScale(bool reciprocal);
    void setRange(double minimum, double maximum);
    void setDefaultValue(double value) { defaultValue_ = value; }
    double defaultValue() const { return defaultValue_; }
    double minimum() const { return min_; }
    double maximum() const { return max_; }

signals:
    void valueChanged();

protected:
    bool eventFilter(QObject* watched, QEvent* event) override;
    void paintEvent(QPaintEvent* event) override;
    void mousePressEvent(QMouseEvent* event) override;
    void mouseMoveEvent(QMouseEvent* event) override;
    void mouseReleaseEvent(QMouseEvent* event) override;
    void resizeEvent(QResizeEvent* event) override;
    QSize sizeHint() const override;

private:
    void setFromX(int x);
    void activateField();
    double valueForX(int x) const;
    int xForValue(double value) const;
    double originFraction() const;
    double fractionForValue(double value) const;
    double valueForFraction(double t) const;

    double min_ = 0.0;
    double max_ = 100.0;
    double value_ = 0.0;
    double defaultValue_ = 0.0;
    int decimals_ = 0;
    QList<QColor> ramp_;
    bool dragging_ = false;
    bool scrubbing_ = false;
    bool updating_ = false;
    bool reciprocal_ = false;
    bool dashedEnd_ = false;
    bool valueFill_ = true;
    int scrubStartX_ = 0;
    double scrubStartValue_ = 0.0;
    QLabel* label_ = nullptr;
    AcrValueField* field_ = nullptr;
};

// A slider with two pointers (a hue range). Both endpoints are editable.
class AcrRangeSlider : public QWidget {
    Q_OBJECT

public:
    AcrRangeSlider(const QString& label, double minimum, double maximum, double lo, double hi,
                   int decimals = 0, QWidget* parent = nullptr);

    double low() const;
    double high() const;
    void setValues(double lo, double hi);
    void setRamp(const QList<QColor>& stops);
    void setBinding(const QByteArray& highKey, double defaultLo, double defaultHi)
    {
        highKey_ = highKey;
        defaultLo_ = defaultLo;
        defaultHi_ = defaultHi;
    }
    QByteArray highKey() const { return highKey_; }
    double defaultLow() const { return defaultLo_; }
    double defaultHigh() const { return defaultHi_; }

signals:
    void valueChanged();

protected:
    void keyPressEvent(QKeyEvent* event) override;
    void paintEvent(QPaintEvent* event) override;
    void mousePressEvent(QMouseEvent* event) override;
    void mouseMoveEvent(QMouseEvent* event) override;
    void mouseReleaseEvent(QMouseEvent* event) override;
    void resizeEvent(QResizeEvent* event) override;
    QSize sizeHint() const override;

private:
    int xForValue(double value) const;
    double valueForX(int x) const;

    double min_ = 0.0;
    double max_ = 360.0;
    double lo_ = 0.0;
    double hi_ = 360.0;
    double defaultLo_ = 0.0;
    double defaultHi_ = 360.0;
    QByteArray highKey_;
    int decimals_ = 0;
    QList<QColor> ramp_;
    void editLimit(bool lower,double value);
    double dragOrigin_=0, dragLo_=0, dragWidth_=0;
    int dragging_ = -1;
    QLabel* label_ = nullptr;
    AcrValueField* lowField_ = nullptr;
    AcrValueField* highField_ = nullptr;
    QLabel* slash_ = nullptr;
};

// Label + combo on one line.
class AcrCombo : public QWidget {
    Q_OBJECT

public:
    AcrCombo(const QString& label, const QStringList& items, const QString& value,
             QWidget* parent = nullptr);

    QString value() const;
    void setValue(const QString& value);
    void setDefaultValue(const QString& value) { defaultValue_ = value; }
    void setEnumItems(const QList<AcrEnumItem>& items) { enumItems_ = items; }
    void reloadFromStored(const QByteArray& raw);

signals:
    void valueChanged();

private:
    QComboBox* combo_ = nullptr;
    QList<AcrEnumItem> enumItems_;
    QString defaultValue_;
};

// A plain checkbox row.
class AcrCheck : public QWidget {
    Q_OBJECT

public:
    explicit AcrCheck(const QString& label, bool checked, QWidget* parent = nullptr);

    void setChecked(bool checked);
    void reloadChecked(bool checked);
    void setDefaultChecked(bool checked) { defaultChecked_ = checked; }
    bool defaultChecked() const { return defaultChecked_; }

signals:
    void toggled(bool checked);

private:
    QCheckBox* box_ = nullptr;
    bool defaultChecked_ = false;
};

// A bold, centred section caption followed by a rule, drawn by `addSection`.
QLabel* acrSection(const QString& text, QWidget* parent);

// Base for a tab panel: owns a pointer to the shared settings map and a
// `changed()` signal the dialog listens to.
class AcrPanel : public QWidget {
    Q_OBJECT

public:
    explicit AcrPanel(AcrSettings* settings, QWidget* parent = nullptr);

    AcrSlider* addSlider(QVBoxLayout* column, const QByteArray& key, const QString& label,
                         double minimum, double maximum, int decimals, double defaultValue = 0.0,
                         const QList<QColor>& ramp = {});
    AcrRangeSlider* addRangeSlider(QVBoxLayout* column, const QByteArray& keyLo,
                                   const QByteArray& keyHi, const QString& label, double minimum,
                                   double maximum, int decimals, double defaultLo, double defaultHi,
                                   const QList<QColor>& ramp = {});
    AcrCombo* addCombo(QVBoxLayout* column, const QByteArray& key, const QString& label,
                       const QStringList& items, const QString& defaultValue = {});
    AcrCombo* addEnumCombo(QVBoxLayout* column, const QByteArray& key, const QString& label,
                           const QList<AcrEnumItem>& items);
    AcrCheck* addCheck(QVBoxLayout* column, const QByteArray& key, const QString& label,
                       bool defaultValue = false);
    void addSection(QVBoxLayout* column, const QString& text);
    void addSeparator(QVBoxLayout* column);
    virtual void reloadFromSettings();
    void restoreDefaults();
    void toggleDefaults();
    void clearToggleState();

signals:
    void changed();
    void settingsReplaced();
    void fieldEdited(const QByteArray& key);

protected:
    AcrSettings* settings_ = nullptr;
    QList<QByteArray> settingKeys_;
private:
    QMap<QByteArray,QByteArray> saved_;
    bool toggling_=false;
};

} // namespace pictura
