#pragma once

#include "batch_dialog.h"

#include <QtCore/QString>

class QCheckBox;
class QLabel;

namespace pictura {

// File > Automate > Create Droplet…: where the droplet is saved, the shared
// Batch options, and the optional `.desktop` launcher.
class CreateDropletDialog : public BatchDialog {
    Q_OBJECT

public:
    explicit CreateDropletDialog(QWidget* parent = nullptr);

    // Until a location is chosen, the droplet is saved here under the action's
    // name.
    void setFolder(const QString& folder);
    QString dropletPath() const;
    // The `.desktop` file beside the droplet.
    QString launcherPath() const;
    void setLauncherChosen(bool chosen);
    bool launcherChosen() const;

    // Launchers run a host command, which a sandboxed build does not have.
    static bool launcherSupported();

    void setLocationProvider(BatchOptionsWidget::FileProvider provider)
    {
        locationProvider_ = std::move(provider);
    }

protected:
    bool confirmAccept(const BatchOptions& chosen) override;

private:
    void chooseLocation();
    void updateLocation();

    QLabel* location_ = nullptr;
    QCheckBox* launcher_ = nullptr;
    QString folder_;
    QString chosenPath_;
    BatchOptionsWidget::FileProvider locationProvider_;
};

} // namespace pictura
