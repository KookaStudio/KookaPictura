#pragma once

#include <QtCore/QJsonObject>
#include <QtCore/QList>
#include <QtCore/QPair>
#include <QtCore/QStringList>
#include <QtWidgets/QDialog>

#include <functional>

namespace pictura {

class ImageProcessorDialog : public QDialog {
public:
    using ActionLibrary = QList<QPair<QString, QStringList>>;
    explicit ImageProcessorDialog(QWidget* parent = nullptr);
    void setActionLibrary(const ActionLibrary& library);
    void setRunValidator(std::function<QString(const QJsonObject&)> validate);
    QJsonObject settings() const;
    bool setSettings(const QJsonObject& settings);
    bool saveSettings(const QString& path) const;
    bool loadSettings(const QString& path);

private:
    void fillActions();
    void updateEnablement();
    ActionLibrary library_;
    std::function<QString(const QJsonObject&)> validateRun_;
};

} // namespace pictura
