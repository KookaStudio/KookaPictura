#pragma once

#include <QtCore/QString>
#include <QtWidgets/QCheckBox>
#include <QtWidgets/QComboBox>
#include <QtWidgets/QDialog>
#include <QtWidgets/QSpinBox>

class QSlider;

namespace pictura {

class PictureView;

// CS6 Smart Filter Blending Options: a per-filter Blend Mode and Opacity with a
// live Preview checkbox. OK commits one history state; Cancel restores.
class SmartFilterBlendingDialog : public QDialog {
    Q_OBJECT

public:
    SmartFilterBlendingDialog(PictureView& view, const QString& path, int index,
                              QWidget* parent = nullptr);
    ~SmartFilterBlendingDialog() override;

    int opacity() const;
    QString modeKey() const;
    bool apply();

    void reject() override;

private:
    void preview();

    PictureView* view_ = nullptr;
    QString path_;
    int index_ = 0;
    QComboBox* mode_ = nullptr;
    QSlider* opacitySlider_ = nullptr;
    QSpinBox* opacity_ = nullptr;
    QCheckBox* preview_ = nullptr;
    bool applied_ = false;
};

} // namespace pictura
