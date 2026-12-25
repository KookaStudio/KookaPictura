#pragma once

#include "save_format_options.h"

#include <QtCore/QSize>
#include <QtWidgets/QDialog>

class QCheckBox;
class QComboBox;
class QShowEvent;

namespace pictura {
class PictureView;
class Jpeg2000Preview;

class Jpeg2000OptionsDialog : public QDialog {
    Q_OBJECT
public:
    Jpeg2000OptionsDialog(PictureView* view, bool jp2, bool embedProfile,
                          unsigned lossFlags, QWidget* parent = nullptr,
                          const Jpeg2000Options& options = default_save_options().jpeg2000);
    bool embedProfile() const;
    const Jpeg2000Options& options() const { return options_; }
    bool isJp2() const { return jp2_; }
    QSize previewSampleSize() const;
    double zoomFactor() const;

protected:
    void showEvent(QShowEvent* event) override;

private:
    void updateZoomLabel();
    Jpeg2000Options options_;
    bool jp2_;
    bool placed_ = false;
    Jpeg2000Preview* preview_ = nullptr;
    QCheckBox* embed_ = nullptr;
    QComboBox* zoom_ = nullptr;
};
} // namespace pictura
