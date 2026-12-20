#pragma once

#include <QtCore/QString>
#include <QtGui/QPixmap>
#include <QtWidgets/QDialog>

class QCheckBox;
class QLabel;
class QLineEdit;

namespace pictura {

// CS6's New Brush dialog: the current tip's preview, a name, and whether the
// preset captures its size, the tool settings, and the foreground colour.
class NewBrushDialog : public QDialog {
    Q_OBJECT

public:
    NewBrushDialog(const QPixmap& preview, const QString& defaultName,
                   QWidget* parent = nullptr);

    QString name() const;
    bool captureSize() const;
    bool includeToolSettings() const;
    bool includeColor() const;

private:
    QLabel* preview_ = nullptr;
    QLineEdit* name_ = nullptr;
    QCheckBox* captureSize_ = nullptr;
    QCheckBox* includeToolSettings_ = nullptr;
    QCheckBox* includeColor_ = nullptr;
};

} // namespace pictura
