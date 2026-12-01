#include <cstdlib>

#include <QCommandLineParser>
#include <QDir>
#include <QFont>
#include <QFontDatabase>
#include <QApplication>
#include <QQmlApplicationEngine>
#include <QQuickStyle>
#include <QQuickWindow>
#include <QStandardPaths>
#include <QUrl>

#include "app/AppSettings.h"
#include "app/SingleInstance.h"
#include "app/TrayController.h"
#include "app/WindowChrome.h"

namespace {

struct LaunchOptions
{
    bool autostart = false;
    bool reducedMotion = false;
    bool translucencyAllowed = true;
    QString tourDirectory;
    QString settingsPath;
};

LaunchOptions parseLaunchOptions(const QApplication &app)
{
    QCommandLineParser parser;
    parser.setApplicationDescription(QStringLiteral("Alarm, timer and stopwatch tray app"));
    parser.addHelpOption();
    parser.addVersionOption();

    const QCommandLineOption autostart(
        QStringLiteral("autostart"),
        QStringLiteral("Start hidden in the system tray (used by Launch at startup)."));
    const QCommandLineOption reducedMotion(
        QStringLiteral("reduced-motion"),
        QStringLiteral("Start in reduced-motion mode for this session."));
    const QCommandLineOption noTranslucency(
        QStringLiteral("no-translucency"),
        QStringLiteral("Use an opaque window with square corners (for X11 without compositor)."));
    const QCommandLineOption tour(
        QStringLiteral("tour"),
        QStringLiteral("Run the automated demo tour, save screenshots to <dir>, then quit."),
        QStringLiteral("dir"));
    const QCommandLineOption settings(QStringLiteral("settings"),
                                      QStringLiteral("Use <file> to store settings."),
                                      QStringLiteral("file"));
    parser.addOptions({autostart, reducedMotion, noTranslucency, tour, settings});
    parser.process(app);

    LaunchOptions options;
    options.autostart = parser.isSet(autostart);
    options.reducedMotion = parser.isSet(reducedMotion);
    options.translucencyAllowed = !parser.isSet(noTranslucency);
    options.tourDirectory = parser.value(tour);
    options.settingsPath = parser.value(settings);
    if (options.settingsPath.isEmpty()) {
        const QString configDir =
            QStandardPaths::writableLocation(QStandardPaths::AppConfigLocation);
        options.settingsPath = QDir(configDir).filePath(QStringLiteral("settings.ini"));
    }
    return options;
}

void loadBundledFonts()
{
    const QStringList fontFiles{
        QStringLiteral(":/fonts/Inter-Regular.ttf"),  QStringLiteral(":/fonts/Inter-Medium.ttf"),
        QStringLiteral(":/fonts/Inter-SemiBold.ttf"), QStringLiteral(":/fonts/Inter-Bold.ttf"),
        QStringLiteral(":/fonts/Phosphor.ttf"),       QStringLiteral(":/fonts/Phosphor-Fill.ttf"),
    };
    for (const QString &fontFile : fontFiles) {
        if (QFontDatabase::addApplicationFont(fontFile) < 0) {
            qWarning("Could not load bundled font %s", qPrintable(fontFile));
        }
    }

    QFont uiFont(QStringLiteral("Inter"));
    uiFont.setHintingPreference(QFont::PreferVerticalHinting);
    QGuiApplication::setFont(uiFont);
}

} // namespace

int main(int argc, char *argv[])
{
    QApplication app(argc, argv);
    QApplication::setApplicationName(QStringLiteral("TimerTool"));
    QApplication::setApplicationVersion(QStringLiteral(PROJECT_VERSION_STRING));
    // The window hides to the tray instead of ending the program.
    QApplication::setQuitOnLastWindowClosed(false);

    const LaunchOptions options = parseLaunchOptions(app);
    const bool isTour = !options.tourDirectory.isEmpty();

    // The tour is a verification run and must not exchange messages with a real instance.
    SingleInstance singleInstance(QStringLiteral("TimerTool.SingleInstance"));
    if (!isTour && !singleInstance.becomePrimary()) {
        return EXIT_SUCCESS;
    }

    loadBundledFonts();
    // Every control is custom-styled, so use the style designed for customization; native
    // styles would ignore or fight the custom backgrounds.
    QQuickStyle::setStyle(QStringLiteral("Basic"));

    WindowChrome chrome(options.translucencyAllowed);
    AppSettings settings(options.settingsPath);
    TrayController tray;
    QObject::connect(&tray, &TrayController::exitRequested, &app, &QApplication::quit);
    QObject::connect(&singleInstance, &SingleInstance::showRequested, &tray,
                     &TrayController::showWindow);
#ifndef Q_OS_WIN
    // Focus handling of window managers varies; hide-on-focus-loss is a Windows behavior.
    tray.setAutoHideOnFocusLoss(false);
#endif

    QQmlApplicationEngine engine;
    engine.setInitialProperties({
        {QStringLiteral("chrome"), QVariant::fromValue(&chrome)},
        {QStringLiteral("appSettings"), QVariant::fromValue(&settings)},
        {QStringLiteral("tray"), QVariant::fromValue(&tray)},
        {QStringLiteral("reducedMotionForced"), options.reducedMotion},
        {QStringLiteral("tourDirectory"), options.tourDirectory},
    });
    engine.load(QUrl(QStringLiteral("qrc:/qt/qml/TimerTool/Main.qml")));
    if (engine.rootObjects().isEmpty()) {
        return EXIT_FAILURE;
    }
    auto *window = qobject_cast<QQuickWindow *>(engine.rootObjects().constFirst());
    if (!window) {
        return EXIT_FAILURE;
    }
    chrome.attach(*window);
    tray.setWindow(window);

    // Without a tray (or in a tour) a hidden window could never be reopened.
    if (isTour || !tray.isTrayAvailable() || !options.autostart) {
        tray.showWindow();
    }
    return QApplication::exec();
}
