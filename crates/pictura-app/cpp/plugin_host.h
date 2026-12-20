#pragma once

#include <QtCore/QJsonObject>
#include <QtCore/QList>
#include <QtCore/QObject>
#include <QtCore/QPointer>
#include <QtCore/QString>
#include <QtCore/QStringList>

class QAction;
class QMenu;

namespace pictura {

class CommandRegistry;
class PicturaMainWindow;
class PluginErrorBanner;
class PluginManagerDialog;
struct Preferences;

// Owns the process-wide plug-in service for one main window: configures it
// from preferences, refreshes the dynamic menus and surfaces errors.
class PluginHost final : public QObject {
    Q_OBJECT

public:
    explicit PluginHost(PicturaMainWindow& frame);
    ~PluginHost() override;

    void configure(const Preferences& prefs);
    void reload();
    QString pluginDirectory() const;
    QString additionalFolder() const { return additional_; }
    QStringList disabledIds() const { return disabled_; }
    QJsonObject snapshot() const;
    QJsonObject about(const QString& id) const;
    void setEnabled(const QString& id, bool enabled);
    bool dispatch(const QString& id, const QString& route);
    QStringList formatFilters() const;
    void attachMenus(CommandRegistry* commands);
    void openManagerDialog();
    void openAboutDialog(const QString& id = QString());
    void showErrorBanner(const QString& message);
    PluginErrorBanner* banner() const { return banner_; }
    static QString fixturePath(const QString& name);

signals:
    void changed();

private:
    void refreshMenus();
    void updateBanner(const QJsonObject& snapshot);

    PicturaMainWindow& frame_;
    CommandRegistry* commands_ = nullptr;
    QString additional_;
    QStringList disabled_;
    QList<QAction*> dynamicActions_;
    QList<QPointer<QMenu>> dynamicMenus_;
    PluginErrorBanner* banner_ = nullptr;
    QPointer<PluginManagerDialog> managerDialog_;
};

QStringList pluginFormatFilters();

} // namespace pictura
