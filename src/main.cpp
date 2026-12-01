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
#include <QTemporaryDir>
#include <QUrl>

#include "app/AlarmModel.h"
#include "app/AppSettings.h"
#include "app/CompletionController.h"
#include "app/SettingsController.h"
#include "app/SingleInstance.h"
#include "app/SoundService.h"
#include "app/StopwatchController.h"
#include "app/TimerModel.h"
#include "app/TrayController.h"
#include "app/WindowChrome.h"
#include "core/Scheduler.h"
#include "core/Store.h"
#include "platform/CommandLauncher.h"
#include "platform/SystemEvents.h"

namespace {

struct LaunchOptions
{
    bool autostart = false;
    QString dataDirectory;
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
    const QCommandLineOption dataDir(QStringLiteral("data-dir"),
                                     QStringLiteral("Store timers and alarms in <dir>."),
                                     QStringLiteral("dir"));
    parser.addOptions({dataDir, autostart, reducedMotion, noTranslucency, tour, settings});
    parser.process(app);

    LaunchOptions options;
    options.autostart = parser.isSet(autostart);
    options.dataDirectory = parser.value(dataDir);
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
    // Everything the timers need lives outside the UI: the window can be hidden or even
    // destroyed while alarms keep firing.
    // A tour must not touch real data: it works in a throw-away folder.
    QTemporaryDir tourData;
    QString dataDirectory = options.dataDirectory;
    if (dataDirectory.isEmpty()) {
        dataDirectory = isTour ? tourData.path()
                               : QStandardPaths::writableLocation(QStandardPaths::AppLocalDataLocation)
                                     + QStringLiteral("/data");
    }
    timertool::Store store(dataDirectory);
    timertool::Scheduler scheduler(store, timertool::Clock::system());
    SoundService sound;
    CommandLauncher launcher;
    SystemEvents systemEvents;
    TimerModel timerModel(scheduler);
    AlarmModel alarmModel(scheduler);
    StopwatchController stopwatch;
    CompletionController completion(scheduler, sound);
    SettingsController settingsController(scheduler);

    if (!settings.isDefaultSoundConfigured()) {
        settings.setDefaultSound(SoundService::systemDefaultSound());
    }
    sound.setVolume(settings.volume());
    timerModel.setDefaultSound(settings.defaultSound());
    alarmModel.setDefaultSound(settings.defaultSound());
    QObject::connect(&settings, &AppSettings::volumeChanged, &sound, [&] { sound.setVolume(settings.volume()); });
    QObject::connect(&settings, &AppSettings::defaultSoundChanged, &app, [&] {
        timerModel.setDefaultSound(settings.defaultSound());
        alarmModel.setDefaultSound(settings.defaultSound());
    });

    QObject::connect(&scheduler, &timertool::Scheduler::commandRequested, &launcher,
                     [&](const timertool::Completion &completionItem) {
                         const QString error = launcher.launch(completionItem.itemType, completionItem.itemId,
                                                               completionItem.command);
                         if (!error.isEmpty()) {
                             scheduler.setCommandResult(completionItem.itemType, completionItem.itemId, error);
                         }
                     });
    QObject::connect(&launcher, &CommandLauncher::finished, &scheduler,
                     [&](timertool::ItemType type, qint64 id, const QString &error) {
                         scheduler.setCommandResult(type, id, error);
                     });
    QObject::connect(&systemEvents, &SystemEvents::clockChanged, &scheduler,
                     [&] { scheduler.recover(timertool::RecoveryReason::ClockChange); });
    QObject::connect(&systemEvents, &SystemEvents::resumedFromSleep, &scheduler,
                     [&] { scheduler.recover(timertool::RecoveryReason::Resume); });

    TrayController tray;
    const auto updateTray = [&] {
        tray.setNextEventText(scheduler.nextEventText());
        tray.setSilenceAvailable(sound.isCompletionPlaying());
    };
    QObject::connect(&scheduler, &timertool::Scheduler::timersChanged, &tray, updateTray);
    QObject::connect(&scheduler, &timertool::Scheduler::alarmsChanged, &tray, updateTray);
    QObject::connect(&sound, &SoundService::completionPlayingChanged, &tray, updateTray);
    QObject::connect(&tray, &TrayController::silenceRequested, &sound, &SoundService::silence);
    // Quitting stops notifications, so with active items the user must confirm in the window.
    QObject::connect(&tray, &TrayController::exitRequested, &app, [&] {
        if (scheduler.hasActiveItems()) {
            tray.showWindow();
            emit tray.exitConfirmationRequested();
        } else {
            QApplication::quit();
        }
    });
    QObject::connect(&tray, &TrayController::quitConfirmed, &app, &QApplication::quit);
    scheduler.start();
    updateTray();
    QObject::connect(&singleInstance, &SingleInstance::showRequested, &tray,
                     &TrayController::showWindow);

    QQmlApplicationEngine engine;
    engine.setInitialProperties({
        {QStringLiteral("chrome"), QVariant::fromValue(&chrome)},
        {QStringLiteral("appSettings"), QVariant::fromValue(&settings)},
        {QStringLiteral("tray"), QVariant::fromValue(&tray)},
        {QStringLiteral("timerModel"), QVariant::fromValue(&timerModel)},
        {QStringLiteral("alarmModel"), QVariant::fromValue(&alarmModel)},
        {QStringLiteral("stopwatch"), QVariant::fromValue(&stopwatch)},
        {QStringLiteral("completion"), QVariant::fromValue(&completion)},
        {QStringLiteral("sound"), QVariant::fromValue(&sound)},
        {QStringLiteral("settingsController"), QVariant::fromValue(&settingsController)},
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
