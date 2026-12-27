#include <QtCore/QCoreApplication>
#include <QtCore/QDebug>
#include <QtCore/QDir>
#include <QtCore/QFileInfo>
#include <QtCore/QFile>
#include <QtCore/QJsonArray>
#include <QtCore/QJsonDocument>
#include <QtCore/QJsonObject>
#include <QtCore/QProcessEnvironment>
#include <QtCore/QSet>
#include <QtCore/QStringList>
#include <QtCore/QTemporaryDir>
#include <QtCore/QTimer>
#include <QtGui/QAction>
#include <QtGui/QColor>
#include <QtGui/QIcon>
#include <QtGui/QImage>
#include <QtGui/QKeyEvent>
#include <QtGui/QMouseEvent>
#include <QtGui/QPalette>
#include <QtGui/QPixmap>
#include <QtWidgets/QAbstractButton>
#include <QtWidgets/QApplication>
#include <QtWidgets/QDockWidget>
#include <QtWidgets/QLabel>
#include <QtWidgets/QLineEdit>
#include <QtWidgets/QMenu>
#include <QtWidgets/QMenuBar>
#include <QtWidgets/QMessageBox>
#include <QtWidgets/QPushButton>
#include <QtWidgets/QSplitter>
#include <QtWidgets/QStatusBar>
#include <QtWidgets/QTabBar>
#include <QtWidgets/QTabWidget>
#include <QtWidgets/QToolBar>
#include <QtWidgets/QToolButton>
#include <QtWidgets/QTreeView>

#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <optional>

#include "commands.h"
#include <QtCore/QFileInfo>

#include "agent_control.h"
#include "control_server.h"
#include "diagnostic_logging.h"
#include "dialog_chrome.h"
#include "dialogs.h"
#include "fonts.h"
#include "frame.h"
#include "frame_droplet.h"
#include "gpu_probe.h"
#include "icons.h"
#include "visual_assets.h"
#include "image_view.h"
#include "localization.h"
#include "panels/layers_panel.h"
#include "panels/panel_column.h"
#include "panels/panel_group.h"
#include "preferences_dialog.h"
#include "preferences.h"
#include "profile_startup.h"
#include "session.h"
#include "settings_backup.h"
#include "theme.h"
#include "toolbox.h"
#include "tools.h"

#include "api/view_bridge.h"
#include "api/engine_bridge.h"

#include "interop.h"
#include "selftest.h"
#include "selftest_report.h"

#include <cstdlib>
#include <string>

namespace {

// libICE's default IO error handler calls exit() from inside the QApplication
// constructor when the X session manager accepts the connection and then drops
// it (cinnamon-session does this while it believes the session is shutting
// down), leaving only libICE's cryptic line. Explain it from an exit hook armed
// for the constructor alone, so no libICE link is needed.
bool g_constructingApplication = false;
// argv[0] single-quoted for a POSIX shell, so the suggested command pastes as-is.
std::string g_quotedProgramPath = "pictura";

std::string shellQuoted(const char* text)
{
    std::string quoted = "'";
    for (const char* c = text; *c != '\0'; ++c) {
        if (*c == '\'') {
            quoted += "'\\''";
        } else {
            quoted += *c;
        }
    }
    quoted += '\'';
    return quoted;
}

void explainExitDuringStartup()
{
    if (!g_constructingApplication) {
        return;
    }
    const QByteArray sessionManager = qgetenv("SESSION_MANAGER");
    if (sessionManager.isEmpty()) {
        std::fputs("Kooka Pictura could not start: the Qt platform layer exited during "
                   "start-up.\n",
                   stderr);
        return;
    }
    std::fprintf(stderr,
                 "\nKooka Pictura could not start: the Qt platform layer exited during "
                 "start-up.\n"
                 "  If an \"ICE default IO error handler\" line appears above, the desktop "
                 "session manager refused\n"
                 "  or dropped the connection, usually because it believes your session is "
                 "shutting down (a logout\n"
                 "  that never finished). Other Qt applications started from this session "
                 "will fail the same way.\n"
                 "  SESSION_MANAGER=%s\n"
                 "  Fix: log out and back in, or start Pictura without session management:\n"
                 "    env -u SESSION_MANAGER %s\n",
                 sessionManager.constData(), g_quotedProgramPath.c_str());
}

} // namespace

int main(int argc, char* argv[])
{
    if (argc == 2 && std::strcmp(argv[1], "--script-helper") == 0) {
        return pictura::script_helper_child();
    }
    if (argc == 2 && std::strcmp(argv[1], "--version") == 0) {
        std::puts("Kooka Pictura " PICTURA_VERSION);
        return 0;
    }

    // Hidden child mode: create one backend device and run the validation
    // composite. Handled before QApplication so a driver crash kills only this
    // process.
    for (int i = 1; i < argc; ++i) {
        if (std::strcmp(argv[i], "--gpu-probe") == 0) {
            pictura::DiagnosticLogging logging(QString(), false);
            return pictura::runGpuProbeChild(i + 1 < argc ? argv[i + 1] : nullptr);
        }
    }

    // Before QApplication: the bridge needs no display, and stdout is the
    // protocol's, so nothing below may run first.
    QStringList bridgeArgs;
    bool bridge = false;
    for (int i = 1; i < argc; ++i) {
        if (std::strcmp(argv[i], "--mcp") == 0) {
            bridge = true;
        } else {
            bridgeArgs.append(QString::fromLocal8Bit(argv[i]));
        }
    }
    if (bridge) {
        pictura::DiagnosticLogging logging(QString(), false);
        return pictura::AgentControl::runBridge(bridgeArgs);
    }

    // xvfb-run sets DISPLAY but a live Wayland session's WAYLAND_DISPLAY leaks
    // through, so Qt prefers the Wayland plugin. There a popup opened without a
    // preceding input event cannot grab and the compositor dismisses it, which
    // makes the UI self-tests flaky. Route the self-test back to the X display.
    bool selfTestArg = false;
    bool headlessArg = false;
    for (int i = 1; i < argc; ++i) {
        selfTestArg = selfTestArg || std::strcmp(argv[i], "--self-test") == 0;
        headlessArg = headlessArg || std::strcmp(argv[i], "--headless") == 0
            || std::strcmp(argv[i], "--dump-theme") == 0;
    }
    // A headless or theme-dump run must not need X or Wayland; --headless wins
    // over the self-test xcb routing below because it sets the variable that
    // guard checks.
    if (headlessArg && !qEnvironmentVariableIsSet("QT_QPA_PLATFORM")) {
        qputenv("QT_QPA_PLATFORM", "offscreen");
    }
    if (selfTestArg && qEnvironmentVariableIsSet("DISPLAY")
        && qEnvironmentVariableIsSet("WAYLAND_DISPLAY")
        && !qEnvironmentVariableIsSet("QT_QPA_PLATFORM")) {
        qputenv("QT_QPA_PLATFORM", "xcb");
    }

    // Flatpak/Snap sandboxes reach host files only through the desktop portal.
    // The portal platform theme is authoritative there (it wraps the base theme,
    // and the app forces Fusion), so force it even if the sandbox preset a
    // non-portal theme; a native install keeps the built-in enriched dialog.
    if (pictura::usesPortalFileDialog()) {
        qputenv("QT_QPA_PLATFORMTHEME", "xdgdesktopportal");
    }

    std::optional<QTemporaryDir> selfTestStateDir;
    pictura::DiagnosticLogging logging;
    pictura::worker_threads_init();
    if (argc > 0 && argv[0] != nullptr) {
        g_quotedProgramPath = shellQuoted(argv[0]);
    }
    g_constructingApplication = true;
    std::atexit(explainExitDuringStartup);
    QApplication app(argc, argv);
    g_constructingApplication = false;
    pictura::visual_assets::load();
    QApplication::setWindowIcon(pictura::icon(QStringLiteral("app")));
    // Pin the UI to the bundled Noto Sans so every OS resolves the same family
    // and the weighted chrome (Medium tab labels, etc.) hits a face that exists.
    pictura::applyBundledUiFont();
    pictura::installDialogChrome();

    const QStringList args = app.arguments();
    bool selfTest = false;
    bool interopProbe = false;
    bool headless = false;
    bool control = false;
    bool exitOnDisconnect = false;
    bool dumpTheme = false;
    QString psdPath;
    QString controlSocket;
    QString controlTier;
    QString controlApproval;
    QStringList controlRoots;
    QString stateHome;
    // `--droplet <file.opd> <paths…>`: the paths may start with a dash after `--`.
    std::optional<QString> dropletFile;
    QStringList dropletPaths;
    bool pathsOnly = false;
    for (int i = 1; i < args.size(); ++i) {
        if (pathsOnly) {
            dropletPaths.append(QFileInfo(args.at(i)).absoluteFilePath());
        } else if (args.at(i) == QStringLiteral("--droplet")) {
            dropletFile = args.value(++i);
        } else if (dropletFile && args.at(i) == QStringLiteral("--")) {
            pathsOnly = true;
        } else if (args.at(i) == QStringLiteral("--self-test")) {
            selfTest = true;
        } else if (args.at(i) == QStringLiteral("--interop-probe")) {
            interopProbe = true;
        } else if (args.at(i) == QStringLiteral("--headless")) {
            headless = true;
        } else if (args.at(i) == QStringLiteral("--dump-theme")) {
            dumpTheme = true;
        } else if (args.at(i) == QStringLiteral("--control")) {
            control = true;
        } else if (args.at(i) == QStringLiteral("--control-socket") && i + 1 < args.size()) {
            controlSocket = args.at(++i);
        } else if (args.at(i) == QStringLiteral("--control-exit-on-disconnect")) {
            exitOnDisconnect = true;
        } else if (args.at(i) == QStringLiteral("--control-tier") && i + 1 < args.size()) {
            controlTier = args.at(++i);
        } else if (args.at(i) == QStringLiteral("--control-root") && i + 1 < args.size()) {
            controlRoots.append(args.at(++i));
        } else if (args.at(i) == QStringLiteral("--control-approval") && i + 1 < args.size()) {
            controlApproval = args.at(++i);
        } else if (args.at(i) == QStringLiteral("--state-home") && i + 1 < args.size()) {
            stateHome = args.at(++i);
        } else if (dropletFile && !args.at(i).startsWith(QLatin1Char('-'))) {
            dropletPaths.append(QFileInfo(args.at(i)).absoluteFilePath());
        } else if (!args.at(i).startsWith(QLatin1Char('-'))) {
            psdPath = args.at(i);
        }
    }

    // A headless, self-test, or theme-dump run must not touch the network; the
    // frame's update checker reads this before it starts.
    if (selfTest || headless || dumpTheme || dropletFile) {
        qputenv("PICTURA_DISABLE_UPDATE_CHECK", "1");
    }

    // The theme dump is a machine-readable read of the token contract; it needs
    // no window, session store, or document.
    if (dumpTheme) {
        logging.start(QString(), false);
        const auto levelsFor = [](pictura::Theme::ThemeFamily family) {
            QJsonArray levels;
            for (int level = 0; level < pictura::Theme::kLevelCount; ++level) {
                QJsonObject colors;
                QJsonObject metrics;
                for (const pictura::ThemeToken& token : pictura::Theme::tokens(family, level)) {
                    (token.color ? colors : metrics).insert(token.key, token.value);
                }
                QJsonObject entry;
                entry.insert(QStringLiteral("level"), level);
                entry.insert(QStringLiteral("colors"), colors);
                entry.insert(QStringLiteral("metrics"), metrics);
                levels.append(entry);
            }
            return levels;
        };
        QJsonObject root;
        root.insert(QStringLiteral("defaultLevel"), pictura::Theme::kDefaultLevel);
        root.insert(QStringLiteral("levelCount"), pictura::Theme::kLevelCount);
        root.insert(QStringLiteral("levels"), levelsFor(pictura::Theme::kDefaultFamily));
        // Every family, keyed by name, so the dump covers the whole contract.
        QJsonArray families;
        for (const pictura::Theme::ThemeFamily family :
             {pictura::Theme::ThemeFamily::Dark, pictura::Theme::ThemeFamily::Light,
              pictura::Theme::ThemeFamily::Midnight, pictura::Theme::ThemeFamily::Sand,
              pictura::Theme::ThemeFamily::BusinessClass,
              pictura::Theme::ThemeFamily::Flamingo,
              pictura::Theme::ThemeFamily::Corrosion}) {
            QJsonObject entry;
            entry.insert(QStringLiteral("name"), pictura::Theme::familyName(family));
            entry.insert(QStringLiteral("levels"), levelsFor(family));
            families.append(entry);
        }
        root.insert(QStringLiteral("families"), families);
        const QByteArray json = QJsonDocument(root).toJson(QJsonDocument::Indented);
        std::fwrite(json.constData(), 1, static_cast<std::size_t>(json.size()), stdout);
        std::fflush(stdout);
        return 0;
    }

    // A bare --headless run has nothing to show and no way to quit; run the
    // bridge self-test instead of blocking in the event loop. Control mode keeps
    // its own event loop, so it must not be turned into a self-test.
    if (headless && !selfTest && !control && !dropletFile && psdPath.isEmpty()) {
        selfTest = true;
    }

    const auto isolateProfile = [](const QString& root) {
        const QDir directory(root);
        qputenv("XDG_STATE_HOME", directory.absolutePath().toUtf8());
        qputenv("XDG_CONFIG_HOME", directory.absoluteFilePath(QStringLiteral("config")).toUtf8());
    };
    if (!stateHome.isEmpty()) {
        isolateProfile(stateHome);
    }

    // Self-test must use its own profile even when a caller passed --state-home.
    if (selfTest) {
        selfTestStateDir.emplace();
        if (!selfTestStateDir->isValid()) {
            // Never fall back to the real store: a self-test run must not write
            // the user's session. Report through the harness so the FAIL token
            // and the SUMMARY counters come from one place.
            return pictura::selfTest().failRun(
                "state_home_temp_dir", pictura::selftest_codes::kCode199,
                "cannot create the self-test state dir");
        }
        isolateProfile(selfTestStateDir->path());
    }
    logging.start(qEnvironmentVariable("XDG_STATE_HOME"), true);

    if (interopProbe) {
        pictura::PictureView probe;
        const bool prepared = probe.gpu_interop_prepare();
        if (!prepared) {
            std::fprintf(stderr, "pictura interop-probe: no Vulkan device\n");
            return 0;
        }
        const std::int32_t result = pictura_try_qrhi_import(probe.gpu_vk_instance(),
                                                            probe.gpu_vk_physical_device(),
                                                            probe.gpu_vk_device(),
                                                            probe.gpu_vk_queue_family(),
                                                            probe.gpu_vk_image(),
                                                            probe.gpu_image_width(),
                                                            probe.gpu_image_height());
        std::fprintf(stderr, "pictura interop-probe: qrhi_import=%d\n", result);
        std::fflush(stderr);
        return 0;
    }

    const bool interactiveProfile = !selfTest && !headless && !control && !dropletFile;
    pictura::setProfileReadOnly(dropletFile && !selfTest);
    QString profileWarning;
    auto profile = pictura::prepareProfile(args, interactiveProfile, &profileWarning);
    if (!profile) {
        qWarning().noquote() << "pictura: profile could not be opened:" << profileWarning;
        if (interactiveProfile) {
            QMessageBox::warning(nullptr, QObject::tr("Preferences"),
                                 QObject::tr("The profile could not be opened. %1").arg(profileWarning));
        }
        if (selfTest) {
            const int rc = pictura::selfTest().failRun(
                "profile_open", pictura::selftest_codes::kCode555,
                "profile could not be opened: %s", qPrintable(profileWarning));
            return rc <= 255 ? rc : 1;
        }
        return 2;
    }
    if (!profileWarning.isEmpty()) {
        qWarning().noquote() << "pictura: preferences reset refused:" << profileWarning;
    }
    QString preferenceNotice;
    pictura::initializePreferences(&preferenceNotice);
    if (!preferenceNotice.isEmpty()) {
        if (!profileWarning.isEmpty()) {
            profileWarning += QLatin1Char('\n');
        }
        profileWarning += preferenceNotice;
    }

    // Select and pin one backend before the frame's startup probe. Linux is a
    // no-op; Windows probes candidates in a child process.
    pictura::prepareGpuBackend();

    // A staged settings import is applied before the frame loads the session,
    // the workspaces, or the Actions palette. A corrupt file is quarantined by
    // the store and the launch continues with the existing settings.
    QString settingsImportError;
    if (!dropletFile && !pictura::applyPendingSettingsImport(&settingsImportError)) {
        qWarning().noquote() << "pictura: settings import was not applied:"
                             << settingsImportError;
    }

    if (selfTest) {
        QLocale::setDefault(QLocale::c());
    }
    const QString startupUiLanguage = selfTest ? QStringLiteral("en") : pictura::loadPreferences().uiLanguage;
    auto translator = pictura::installStartupUiTranslation(startupUiLanguage, selfTest);
    pictura::PicturaMainWindow frame(nullptr, !selfTest && !headless && !dropletFile,
                                     startupUiLanguage);
    // Crash recovery runs only for an interactive launch: the self-test, a
    // headless run, and control mode must neither write snapshots nor raise the
    // recovery prompt.
    const bool recovery = interactiveProfile;
    if (recovery) {
        frame.enableRecovery();
    }
    // `File > Exit` / Ctrl+Q call `qApp->quit()`, which leaves the event loop
    // without running `closeEvent`; save on the application's quit signal so
    // every quit path persists the session. The `closeEvent` save is unchanged
    // (and idempotent).
    QObject::connect(&app, &QApplication::aboutToQuit, &frame,
                     &pictura::PicturaMainWindow::cancelAllOpens);
    QObject::connect(&app, &QApplication::aboutToQuit, &frame,
                     &pictura::PicturaMainWindow::saveSession);
    pictura::history_log_start();
    const auto closeHistoryLog = [&frame] {
        for (int i = 0; i < frame.documentCount(); ++i) {
            if (const auto* view = frame.viewAt(i); view && view->has_document()) {
                pictura::history_log_close(frame.documentName(i));
            }
        }
        pictura::history_log_quit();
        pictura::history_log_shutdown();
    };
    QObject::connect(&app, &QApplication::aboutToQuit, &frame, closeHistoryLog);

    if (dropletFile && !selfTest) {
        const int status = pictura::runDroplet(frame, *dropletFile, dropletPaths, headless);
        // No event loop ran to quit, so `aboutToQuit` is never emitted.
        closeHistoryLog();
        return status;
    }

    bool documentMode = false;
    if (!selfTest && !psdPath.isEmpty()) {
        documentMode = frame.openPath(psdPath);
    }
    // A normal launch opens no document; only the self-test keeps the scratch
    // white document its null_image/fresh_white/gpu_blank checks need. The GPU
    // smoke probe reports 0 = no GPU, 1 = rendered non-blank, 2 = blank. The
    // probe never replaces the document image (E1), so the scratch document
    // presents pure white rather than the probe's gradient.
    int gpu = 0;
    if (pictura::launchCreatesScratchDocument(selfTest, documentMode)) {
        frame.newDocument(QStringLiteral("Untitled"), 512, 512, QStringLiteral("rgb"), 8,
                          QStringLiteral("white"));
        if (pictura::PictureView* scratch = frame.activeView()) {
            gpu = scratch->render_gpu();
            frame.refresh();
        }
    }
    pictura::PictureView* view = frame.activeView();
    const QImage image = view ? view->image() : QImage();

    // The frame applies the default size (or the stored geometry) in its
    // constructor; resizing here would clobber the restored window geometry.
    frame.show();
    if (interactiveProfile && !profileWarning.isEmpty()) {
        frame.statusBar()->showMessage(profileWarning, 15000);
    }
    if (recovery) {
        QTimer::singleShot(0, &frame, &pictura::PicturaMainWindow::offerRecovery);
        new pictura::AgentControl(&frame);
    }

    if (selfTest) {
        // The checks exercise the full tool grid; give the scratch window enough
        // height that the compact Tools layout is not clipped.
        frame.resize(frame.width(), qMax(frame.height(), 1200));
        // The checks predate Show Transform Controls being on by default and
        // read canvas pixels with the Move tool active; run them with the box
        // off (tst_transform_controls covers it). The state dir is temporary.
        if (auto* tools = frame.findChild<pictura::ToolController*>()) {
            if (auto* move = tools->optionsFor<pictura::MoveGroup>(pictura::ToolId::Move)) {
                pictura::MoveOptions options = move->get();
                options.showTransformControls = false;
                move->set(options);
            }
        }
        const int rc = runSelfTest(app, headless, psdPath, frame, view, image,
                                   documentMode, gpu);
        if (rc != 0) {
            // The status cannot carry a code above 255, and a whole multiple of
            // 256 truncates to zero. The FAIL token keeps the true code; only the
            // status is normalized, so no failure can report success.
            return rc <= 255 ? rc : 1;
        }
    }

    if (control) {
        // No modal may be reachable from a control request.
        pictura::setUnsavedPromptInteractive(false);
        pictura::setNonInteractiveUnsavedChoice(pictura::UnsavedChoice::Discard);
        pictura::setTransformPromptInteractive(false);
        pictura::setCropPromptInteractive(false);
        pictura::ControlServer controlServer(&frame, controlSocket);
        if (!controlTier.isEmpty()) {
            pictura::ControlPolicy policy;
            policy.restricted = true;
            policy.allowEdit =
                controlTier == QStringLiteral("edit") || controlTier == QStringLiteral("save");
            policy.allowSave = controlTier == QStringLiteral("save");
            if (!policy.allowEdit && controlTier != QStringLiteral("read")) {
                std::fprintf(stderr, "pictura control: FAIL: tier must be read, edit, or save\n");
                return 2;
            }
            if (controlApproval == QStringLiteral("allow-all")) {
                policy.approval = pictura::ApprovalMode::AllowAll;
            }
            for (const QString& root : controlRoots) {
                policy.roots.append(QFileInfo(root).canonicalFilePath());
            }
            policy.denied =
                pictura::protectedDirectories(pictura::sessionFilePath(), controlServer.socketPath(),
                                              pictura::configurationDirectory());
            controlServer.setPolicy(policy);
        }
        if (!controlServer.listen()) {
            std::fprintf(stderr, "pictura control: FAIL: cannot listen on %s\n",
                         qPrintable(controlServer.socketPath()));
            std::fflush(stderr);
            return 153;
        }
        std::fprintf(stderr, "pictura control: %s\n", qPrintable(controlServer.socketPath()));
        std::fprintf(stderr, "pictura control token: %s\n",
                     qPrintable(controlServer.tokenPath()));
        std::fflush(stderr);
        QObject::connect(&app, &QApplication::aboutToQuit, &controlServer,
                         &pictura::ControlServer::shutdown);
        if (exitOnDisconnect) {
            QObject::connect(&controlServer, &pictura::ControlServer::lastClientLeft, &app,
                             &QApplication::quit, Qt::QueuedConnection);
        }
        return app.exec();
    }

    return app.exec();
}
