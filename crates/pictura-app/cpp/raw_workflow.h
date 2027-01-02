#pragma once
#include "acr/acr_settings.h"
#include <QDialog>
#include <QJsonObject>
#include <QSettings>
#include <QSet>

class QComboBox;
class QCheckBox;
class QSpinBox;

namespace pictura {
class PictureView;
QSettings rawPreferences();
QStringList rawBracketSizes(int count);
bool rawAutoDevelop(const QString& path);
QMap<QString, QString> rawInfo(PictureView* view);
QString rawDefault(const QMap<QString, QString>& info);
void saveRawDefault(const QMap<QString, QString>& info, int scope, const QString& text);
QSet<int> chooseRawGroups(QWidget* parent);
void copyRawGroups(AcrSettings& target, const AcrSettings& source, const QSet<int>& groups);
class RawWorkflowDialog : public QDialog {
public:
    explicit RawWorkflowDialog(const QJsonObject& current, QWidget* parent = nullptr);
    QJsonObject options() const;

private:
    QComboBox *profile_, *depth_, *target_, *amount_;
    QSpinBox *width_, *height_, *ppi_;
    QCheckBox *object_, *enhance_;
};
}
