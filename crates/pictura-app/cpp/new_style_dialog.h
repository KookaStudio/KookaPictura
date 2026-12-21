#pragma once

// The shared New Style dialog: Name, Include Layer Effects and Include Layer
// Blending Options. Both boxes default on; at least one is required.

#include <QtCore/QString>
#include <QtWidgets/QDialog>

class QCheckBox;
class QLineEdit;
class QPushButton;

namespace pictura {

class NewStyleDialog : public QDialog {
    Q_OBJECT

public:
    NewStyleDialog(const QString& defaultName, bool hasEffects, QWidget* parent = nullptr);

    QString name() const;
    bool includeEffects() const;
    bool includeBlending() const;

    void accept() override;

private:
    bool valid() const;
    void updateOk();

    QLineEdit* name_ = nullptr;
    QCheckBox* effects_ = nullptr;
    QCheckBox* blending_ = nullptr;
    QPushButton* ok_ = nullptr;
};

} // namespace pictura
