#pragma once

#include <QtCore/QJsonObject>
#include <QtCore/QString>
#include <QtWidgets/QDialog>

class QLabel;

namespace pictura {

class AboutPluginDialog final : public QDialog {
    Q_OBJECT

public:
    explicit AboutPluginDialog(const QJsonObject& about, QWidget* parent = nullptr);

    QString textForTest() const { return text_; }
    static QString formatText(const QJsonObject& about);

private:
    QString text_;
    QLabel* label_ = nullptr;
};

} // namespace pictura
