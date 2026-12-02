#pragma once

#include "web_output_settings.h"

#include <QtCore/QString>
#include <QtWidgets/QDialog>

class QComboBox;
class QLineEdit;

namespace pictura {

// Save Optimized As: the output file name, Format (HTML and Images / Images
// Only / HTML Only), slice selection and the Table/CSS layout.
class SaveOptimizedDialog : public QDialog {
    Q_OBJECT

public:
    enum Format { HtmlAndImages, ImagesOnly, HtmlOnly };
    enum Layout { Table, Css };

    explicit SaveOptimizedDialog(const QString& defaultPath, QWidget* parent = nullptr,
                                 bool hasSelection = false, WebOutputSettings output = {});

    QString path() const;
    int format() const;
    int layout() const;
    bool selectedOnly() const;
    WebOutputSettings outputSettings() const;

private:
    WebOutputSettings output_;
    QLineEdit* path_ = nullptr;
    QComboBox* format_ = nullptr;
    QComboBox* layout_ = nullptr;
    QComboBox* slices_ = nullptr;
};

} // namespace pictura
