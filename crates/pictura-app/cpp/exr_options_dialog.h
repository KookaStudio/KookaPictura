#pragma once

#include <QtWidgets/QDialog>

#include "save_format_options.h"

class QComboBox;

namespace pictura {

// OpenEXR Options (#1507, post-CS6): half or full float samples, and the file
// compression. The compression index is the engine's code
// (`pictura_codec::ExrOptions`).
class ExrOptionsDialog : public QDialog {
    Q_OBJECT
public:
    explicit ExrOptionsDialog(const SaveFormatOptions& initial, QWidget* parent = nullptr);
    bool half() const;
    int compression() const;
private:
    QComboBox* pixelType_ = nullptr;
    QComboBox* compression_ = nullptr;
};

} // namespace pictura
