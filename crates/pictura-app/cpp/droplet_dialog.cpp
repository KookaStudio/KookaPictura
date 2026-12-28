#include "droplet_dialog.h"

#include "dialogs.h"

#include <QtCore/QDir>
#include <QtCore/QFileInfo>
#include <QtCore/QRegularExpression>
#include <QtWidgets/QCheckBox>
#include <QtWidgets/QFileDialog>
#include <QtWidgets/QGroupBox>
#include <QtWidgets/QHBoxLayout>
#include <QtWidgets/QLabel>
#include <QtWidgets/QPushButton>
#include <QtWidgets/QVBoxLayout>

namespace pictura {

CreateDropletDialog::CreateDropletDialog(QWidget* parent)
    : BatchDialog(parent, BatchOptionsWidget::Mode::Droplet)
    , folder_(QDir::homePath())
{
    setObjectName(QStringLiteral("createDropletDialog"));
    setWindowTitle(tr("Create Droplet"));

    auto* save = new QGroupBox(tr("Save Droplet In"), this);
    auto* row = new QHBoxLayout(save);
    auto* choose = new QPushButton(tr("Choose…"), save);
    choose->setObjectName(QStringLiteral("dropletChoose"));
    location_ = new QLabel(save);
    location_->setObjectName(QStringLiteral("dropletLocation"));
    location_->setTextInteractionFlags(Qt::TextSelectableByMouse);
    location_->setTextFormat(Qt::PlainText);
    location_->setWordWrap(true);
    row->addWidget(choose);
    row->addWidget(location_, 1);
    connect(choose, &QPushButton::clicked, this, &CreateDropletDialog::chooseLocation);

    launcher_ = new QCheckBox(tr("Also create desktop launcher"), this);
    launcher_->setObjectName(QStringLiteral("dropletLauncher"));
    launcher_->setToolTip(tr("Writes a .desktop file beside the droplet. Drop files or folders "
                             "on it to process them."));
    launcher_->setVisible(launcherSupported());

    auto* column = static_cast<QVBoxLayout*>(layout());
    column->insertWidget(0, save);
    column->insertWidget(column->count() - 1, launcher_);
    connect(optionsWidget(), &BatchOptionsWidget::actionChanged, this,
            &CreateDropletDialog::updateLocation);
    updateLocation();
}

bool CreateDropletDialog::launcherSupported()
{
#ifdef Q_OS_LINUX
    return !usesPortalFileDialog();
#else
    return false;
#endif
}

void CreateDropletDialog::setFolder(const QString& folder)
{
    folder_ = QFileInfo(folder).isDir() ? folder : QDir::homePath();
    updateLocation();
}

QString CreateDropletDialog::dropletPath() const
{
    if (!chosenPath_.isEmpty()) {
        return chosenPath_;
    }
    static const QRegularExpression unsafe(QStringLiteral("[\\x00-\\x1f\\x7f/\\\\:*?\"<>|]"));
    QString name = options().action;
    name.replace(unsafe, QStringLiteral("_"));
    if (name.isEmpty()) {
        name = QStringLiteral("Droplet");
    }
    return QDir(folder_).filePath(name + QStringLiteral(".opd"));
}

QString CreateDropletDialog::launcherPath() const
{
    const QFileInfo droplet(dropletPath());
    return droplet.dir().filePath(droplet.completeBaseName() + QStringLiteral(".desktop"));
}

void CreateDropletDialog::setLauncherChosen(bool chosen)
{
    launcher_->setChecked(chosen);
}

bool CreateDropletDialog::launcherChosen() const
{
    return launcherSupported() && launcher_->isChecked();
}

void CreateDropletDialog::updateLocation()
{
    location_->setText(QDir::toNativeSeparators(dropletPath()));
}

void CreateDropletDialog::chooseLocation()
{
    const QString title = tr("Save droplet as");
    // confirmAccept asks about replacing, once the suffix is settled.
    QString path = locationProvider_
        ? locationProvider_(title, dropletPath())
        : QFileDialog::getSaveFileName(this, title, dropletPath(),
                                       tr("Kooka Pictura droplet (*.opd)"), nullptr,
                                       QFileDialog::DontConfirmOverwrite);
    if (path.isEmpty()) {
        return;
    }
    if (!path.endsWith(QStringLiteral(".opd"), Qt::CaseInsensitive)) {
        path += QStringLiteral(".opd");
    }
    chosenPath_ = path;
    updateLocation();
}

bool CreateDropletDialog::confirmAccept(const BatchOptions&)
{
    QStringList replaced;
    if (QFileInfo::exists(dropletPath())) {
        replaced << QDir::toNativeSeparators(dropletPath());
    }
    if (launcherChosen() && QFileInfo::exists(launcherPath())) {
        replaced << QDir::toNativeSeparators(launcherPath());
    }
    return replaced.isEmpty()
        || confirm(tr("These files already exist and will be replaced:\n%1")
                       .arg(replaced.join(QLatin1Char('\n'))));
}

} // namespace pictura

#include "moc_droplet_dialog.cpp"
