#pragma once

#include <QtCore/QString>
#include <QtWidgets/QDialog>

namespace pictura {

class ImageProcessorProfileDialog : public QDialog {
public:
    explicit ImageProcessorProfileDialog(QWidget* parent = nullptr);
    QString profileId() const;
};

} // namespace pictura
