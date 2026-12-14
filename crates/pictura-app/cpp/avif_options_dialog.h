#pragma once

#include <QtWidgets/QDialog>

#include "save_format_options.h"

class QCheckBox;
class QComboBox;
class QSlider;
class QSpinBox;

namespace pictura {

// AVIF Options (#1834, post-CS6): Quality 0-100, encoder Speed 0-10, Near
// Lossless, and 4:4:4 or 4:2:0 chroma. Near Lossless disables Quality and
// Chroma; the encoder codes no true lossless AV1 (see avif/encode.rs).
class AvifOptionsDialog : public QDialog {
    Q_OBJECT
public:
    explicit AvifOptionsDialog(const SaveFormatOptions& initial, QWidget* parent = nullptr);
    int quality() const;
    int speed() const;
    bool lossless() const;
    bool chroma444() const;
private:
    QSlider* qualitySlider_ = nullptr;
    QSpinBox* quality_ = nullptr;
    QSlider* speed_ = nullptr;
    QCheckBox* lossless_ = nullptr;
    QComboBox* chroma_ = nullptr;
};

} // namespace pictura
