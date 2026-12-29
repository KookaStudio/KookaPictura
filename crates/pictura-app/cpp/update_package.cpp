#include "update_package.h"

#include <QtCore/QCoreApplication>
#include <QtCore/QDir>
#include <QtCore/QFile>
#include <QtCore/QFileInfo>
#include <QtCore/QProcess>
#include <QtCore/QProcessEnvironment>
#include <QtCore/QSettings>
#include <QtCore/QStandardPaths>
#include <QtCore/QtGlobal>

namespace pictura {

namespace {

QString canonicalOrClean(const QString& path)
{
    if (path.isEmpty()) {
        return {};
    }
    const QString canonical = QFileInfo(path).canonicalFilePath();
    return canonical.isEmpty() ? QDir::cleanPath(path) : canonical;
}

bool isUnderInstallPrefix(const QString& path)
{
    return path == QStringLiteral("/opt/kooka-pictura")
        || path.startsWith(QStringLiteral("/opt/kooka-pictura/"));
}

bool isX86_64(const QString& architecture)
{
    const QString lower = architecture.toLower();
    return lower == QStringLiteral("x86_64") || lower == QStringLiteral("amd64")
        || lower == QStringLiteral("x64");
}

bool isAarch64(const QString& architecture)
{
    const QString lower = architecture.toLower();
    return lower == QStringLiteral("arm64") || lower == QStringLiteral("aarch64");
}

PackageMethod packageMethodFromMarker(const QString& marker)
{
    const QString value = marker.trimmed().toLower();
    if (value == QStringLiteral("appimage")) {
        return PackageMethod::AppImage;
    }
    if (value == QStringLiteral("flatpak")) {
        return PackageMethod::Flatpak;
    }
    if (value == QStringLiteral("snap")) {
        return PackageMethod::Snap;
    }
    if (value == QStringLiteral("deb")) {
        return PackageMethod::Deb;
    }
    if (value == QStringLiteral("rpm")) {
        return PackageMethod::Rpm;
    }
    if (value == QStringLiteral("aur")) {
        return PackageMethod::Aur;
    }
    if (value == QStringLiteral("windows-setup")) {
        return PackageMethod::WindowsSetup;
    }
    if (value == QStringLiteral("windows-portable")) {
        return PackageMethod::WindowsPortable;
    }
    if (value == QStringLiteral("macos-dmg")) {
        return PackageMethod::MacDmg;
    }
    return PackageMethod::Development;
}

QString packageMarkerPath(const QString& executablePath)
{
    const QDir directory(QFileInfo(executablePath).absolutePath());
#ifdef Q_OS_WIN
    return QDir::cleanPath(directory.filePath(QStringLiteral("../package-method")));
#elif defined(Q_OS_MACOS)
    return QDir::cleanPath(directory.filePath(QStringLiteral("../Resources/package-method")));
#else
    return QDir::cleanPath(
        directory.filePath(QStringLiteral("../share/kooka-pictura/package-method")));
#endif
}

QString shellQuote(const QString& value)
{
    QString escaped = value;
    escaped.replace(QLatin1Char('\''), QStringLiteral("'\\''"));
    return QLatin1Char('\'') + escaped + QLatin1Char('\'');
}

} // namespace

PackageMethod detectPackageMethod(const PackageDetectionInput& input)
{
    if (!input.environment.value(QStringLiteral("FLATPAK_ID")).isEmpty()) {
        return PackageMethod::Flatpak;
    }
    if (!input.environment.value(QStringLiteral("SNAP")).isEmpty()) {
        return PackageMethod::Snap;
    }
    if (!input.environment.value(QStringLiteral("APPIMAGE")).isEmpty()) {
        return PackageMethod::AppImage;
    }

    const PackageMethod marker = packageMethodFromMarker(input.packageMarker);
    if (marker != PackageMethod::Development) {
        return marker;
    }

    const QString os = input.os.toLower();
    if (os == QStringLiteral("windows")) {
        return input.windowsInstallMarker ? PackageMethod::WindowsSetup
                                          : PackageMethod::WindowsPortable;
    }
    if (os == QStringLiteral("macos")) {
        const QString path = canonicalOrClean(input.executablePath);
        return path.contains(QStringLiteral(".app/Contents/MacOS/")) ? PackageMethod::MacDmg
                                                                     : PackageMethod::Development;
    }

    const QString path = canonicalOrClean(input.executablePath);
    if (isUnderInstallPrefix(path)) {
        if (input.debPackageInstalled) {
            return PackageMethod::Deb;
        }
        if (input.rpmPackageInstalled) {
            return PackageMethod::Rpm;
        }
    }
    return PackageMethod::Development;
}

PackageMethod detectPackageMethod()
{
    PackageDetectionInput input;
#ifdef Q_OS_WIN
    input.os = QStringLiteral("windows");
#elif defined(Q_OS_MACOS)
    input.os = QStringLiteral("macos");
#else
    input.os = QStringLiteral("linux");
#endif
    input.executablePath = QCoreApplication::applicationFilePath();
    const QProcessEnvironment environment = QProcessEnvironment::systemEnvironment();
    for (const QString& key : environment.keys()) {
        input.environment.insert(key, environment.value(key));
    }

    QFile marker(packageMarkerPath(input.executablePath));
    if (marker.open(QIODevice::ReadOnly | QIODevice::Text)) {
        input.packageMarker = QString::fromUtf8(marker.readLine()).trimmed();
    }

#ifdef Q_OS_WIN
    QSettings settings(QStringLiteral("HKEY_LOCAL_MACHINE\\Software\\KookaPictura"),
                       QSettings::NativeFormat);
    const QString installDir = settings.value(QStringLiteral("InstallDir")).toString();
    if (!installDir.isEmpty()) {
        const QString executable = QDir::cleanPath(input.executablePath);
        const QString prefix = QDir::cleanPath(installDir) + QLatin1Char('/');
        input.windowsInstallMarker = executable.startsWith(prefix);
    }
#endif

#ifdef Q_OS_LINUX
    const QString executable = canonicalOrClean(input.executablePath);
    if (isUnderInstallPrefix(executable)) {
        input.debPackageInstalled =
            QFileInfo(QStringLiteral("/var/lib/dpkg/info/kooka-pictura.list")).isFile();
        if (!input.debPackageInstalled) {
            const QString rpm = QStandardPaths::findExecutable(QStringLiteral("rpm"));
            if (!rpm.isEmpty()) {
                QProcess process;
                process.start(rpm, {QStringLiteral("-q"), QStringLiteral("kooka-pictura")});
                input.rpmPackageInstalled =
                    process.waitForFinished(500) && process.exitStatus() == QProcess::NormalExit
                    && process.exitCode() == 0;
            }
        }
    }
#endif

    return detectPackageMethod(input);
}

QString packageMethodName(PackageMethod method)
{
    switch (method) {
    case PackageMethod::AppImage:
        return QStringLiteral("AppImage");
    case PackageMethod::Flatpak:
        return QStringLiteral("Flatpak");
    case PackageMethod::Snap:
        return QStringLiteral("Snap");
    case PackageMethod::Deb:
        return QStringLiteral("deb package");
    case PackageMethod::Rpm:
        return QStringLiteral("rpm package");
    case PackageMethod::Aur:
        return QStringLiteral("AUR package");
    case PackageMethod::WindowsSetup:
        return QStringLiteral("Windows installer");
    case PackageMethod::WindowsPortable:
        return QStringLiteral("Windows portable");
    case PackageMethod::MacDmg:
        return QStringLiteral("macOS DMG");
    case PackageMethod::Development:
        return QStringLiteral("Development build");
    }
    return {};
}

bool packageMethodSelfUpdates(PackageMethod method)
{
    return method == PackageMethod::AppImage || method == PackageMethod::WindowsSetup
        || method == PackageMethod::MacDmg || method == PackageMethod::Deb
        || method == PackageMethod::Rpm;
}

bool packageMethodUsesPackageManager(PackageMethod method)
{
    return method == PackageMethod::Flatpak || method == PackageMethod::Snap
        || method == PackageMethod::Deb || method == PackageMethod::Rpm
        || method == PackageMethod::Aur;
}

QString packageAssetSuffix(PackageMethod method, const QString& architecture)
{
    if (method == PackageMethod::MacDmg) {
        if (isAarch64(architecture)) {
            return QStringLiteral("-macOS.dmg");
        }
        return isX86_64(architecture) ? QStringLiteral("-macOS-x86_64.dmg") : QString();
    }
    if (method == PackageMethod::WindowsSetup || method == PackageMethod::WindowsPortable) {
        if (!isX86_64(architecture)) {
            return {};
        }
        return method == PackageMethod::WindowsSetup
            ? QStringLiteral("-windows-x64-setup.exe")
            : QStringLiteral("-windows-x64-portable.zip");
    }
    if (isAarch64(architecture)) {
        switch (method) {
        case PackageMethod::AppImage:
            return QStringLiteral("-aarch64.AppImage");
        case PackageMethod::Deb:
            return QStringLiteral("_arm64.deb");
        case PackageMethod::Rpm:
            return QStringLiteral("-1.aarch64.rpm");
        default:
            return {};
        }
    }
    if (method == PackageMethod::Development || !isX86_64(architecture)) {
        return {};
    }
    switch (method) {
    case PackageMethod::AppImage:
        return QStringLiteral("-x86_64.AppImage");
    case PackageMethod::Deb:
        return QStringLiteral("_amd64.deb");
    case PackageMethod::Rpm:
        return QStringLiteral("-1.x86_64.rpm");
    case PackageMethod::Snap:
        return QStringLiteral("_amd64.snap");
    case PackageMethod::Flatpak:
        return QStringLiteral("-x86_64.flatpak");
    default:
        return {};
    }
}

QString packageUpdateCommand(PackageMethod method, const QString& version,
                             const QString& architecture)
{
    QString cleanVersion = version.trimmed();
    if (!cleanVersion.isEmpty()
        && (cleanVersion.at(0).unicode() == u'v' || cleanVersion.at(0).unicode() == u'V')) {
        cleanVersion.remove(0, 1);
    }
    switch (method) {
    case PackageMethod::Flatpak:
        return QStringLiteral("flatpak update io.github.KookaStudio.KookaPictura");
    case PackageMethod::Snap:
        return QStringLiteral("snap refresh kooka-pictura");
    case PackageMethod::Aur:
        // The AUR has no official client; yay is the most common helper.
        return QStringLiteral("yay -S kooka-pictura-bin");
    case PackageMethod::Deb:
    case PackageMethod::Rpm: {
        const QString suffix = packageAssetSuffix(method, architecture);
        if (cleanVersion.isEmpty() || suffix.isEmpty()) {
            return {};
        }
        return method == PackageMethod::Deb
            ? QStringLiteral("sudo apt install ./KookaPictura_%1%2").arg(cleanVersion, suffix)
            : QStringLiteral("sudo dnf install ./KookaPictura-%1%2").arg(cleanVersion, suffix);
    }
    default:
        return {};
    }
}

QString packageManagerInstallCommand(PackageMethod method, const QString& packagePath)
{
    const QString quoted = shellQuote(packagePath);
    switch (method) {
    case PackageMethod::Deb:
        return QStringLiteral("pkexec apt-get install -y %1").arg(quoted);
    case PackageMethod::Rpm:
        return QStringLiteral("pkexec dnf install -y %1").arg(quoted);
    default:
        return {};
    }
}

} // namespace pictura
