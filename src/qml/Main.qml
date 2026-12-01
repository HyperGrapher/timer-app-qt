import QtQuick
import TimerTool

// Root window: fixed-size, frameless, portrait. Closing or hiding it never quits; the tray
// controller decides when it is shown. Wires the background, bottom navigation and pages.
Window {
    id: root

    required property WindowChrome chrome
    required property AppSettings appSettings
    required property TrayController tray
    required property TimerModel timerModel
    required property AlarmModel alarmModel
    required property StopwatchController stopwatch
    required property CompletionController completion
    required property SoundService sound
    required property SettingsController settingsController
    required property bool reducedMotionForced
    required property string tourDirectory

    readonly property bool shown: visible && visibility !== Window.Minimized && visibility !== Window.Hidden
    // All decorative endless motion depends on this one flag, so a hidden window renders nothing.
    readonly property bool ambientActive: shown && appSettings.ambientEnabled && !Motion.reducedMotion
    readonly property real frameMargin: chrome.translucent ? Theme.windowShadowMargin : 0
    readonly property real cornerRadius: chrome.translucent ? Theme.radiusWindow : 0

    readonly property var sections: [
        { title: qsTr("Timer"), glyph: Icons.clockCountdown, badge: timerModel.runningCount },
        { title: qsTr("Alarm"), glyph: Icons.alarm, badge: alarmModel.enabledCount },
        { title: qsTr("Stopwatch"), glyph: Icons.timer, badge: 0 },
        { title: qsTr("Settings"), glyph: Icons.gearSix, badge: 0 }
    ]

    // True while a timer or alarm editor is open: Esc must not hide the window then.
    property bool timerEditing: false
    property bool alarmEditing: false

    // Switches tab: moves the pill, spreads the new mood from the tapped icon, re-tints the
    // accent and transitions the page. Safe to call at any rate.
    function navigate(index, originInNav) {
        if (index === Theme.section)
            return;
        const origin = nav.mapToItem(background, originInNav.x, originInNav.y);
        background.spreadMood(Palettes.moods[index], origin);
        Theme.section = index;
        pageHost.show(index);
        appSettings.lastSection = index;
    }

    // The window is as tall as the most demanding tab needs (so no tab has to scroll), at
    // least the standard height, at most what the screen allows. The size does not depend on
    // the selected tab, so switching tabs never resizes it.
    readonly property real nonPageHeight: Theme.titleBarHeight + 8 + Theme.spacingM + Theme.navHeight
                                          + Theme.navInset
    readonly property real contentWidth: Math.min(Theme.windowWidth,
        Screen.desktopAvailableWidth - 2 * Theme.windowScreenMargin - 2 * frameMargin)
    readonly property real contentHeight: Math.min(
        Screen.desktopAvailableHeight - 2 * Theme.windowScreenMargin - 2 * frameMargin,
        Math.max(Theme.windowHeight, pageHost.implicitHeight + nonPageHeight))

    width: contentWidth + 2 * frameMargin
    height: contentHeight + 2 * frameMargin
    minimumWidth: width
    maximumWidth: width
    minimumHeight: height
    maximumHeight: height
    // The tray controller shows the window; it starts hidden.
    visible: false
    title: "TimerTool"
    // Tool: no taskbar button and not in Alt-Tab.
    flags: Qt.Tool | Qt.FramelessWindowHint
    color: chrome.translucent ? "transparent" : Palettes.moods[Theme.section].base

    // Content-driven height changes (a list grows) keep the window centered.
    onHeightChanged: if (visible) Qt.callLater(tray.centerWindow)

    onClosing: close => {
        close.accepted = false;
        tray.hideWindow();
    }

    onVisibleChanged: if (visible && !Motion.reducedMotion) introAnimation.restart()

    // Countdowns, alarm times and the stopwatch only update while the window is visible.
    Binding { target: root.timerModel; property: "ticking"; value: root.shown }
    Binding { target: root.alarmModel; property: "ticking"; value: root.shown }
    Binding { target: root.stopwatch; property: "ticking"; value: root.shown }

    Connections {
        target: root.tray

        function onExitConfirmationRequested() {
            sheet.ask({
                title: qsTr("Exit TimerTool?"),
                message: qsTr("Active timers and alarms cannot notify you while TimerTool is closed."),
                confirmText: qsTr("Exit"),
                danger: true,
                accept: root.tray.confirmQuit
            });
        }
    }

    Binding {
        target: Motion
        property: "reducedMotion"
        value: root.reducedMotionForced || root.appSettings.reducedMotion
    }

    Binding {
        target: Theme
        property: "glassHighlights"
        value: root.appSettings.glassHighlights
    }

    Component.onCompleted: {
        const section = appSettings.lastSection;
        Theme.section = section;
        background.setMood(Palettes.moods[section]);
        pageHost.showImmediately(section);
    }

    AmbientClock {
        id: ambientClock

        running: root.ambientActive
        speed: Theme.ambientSpeeds[root.appSettings.ambientSpeed]
        frameRate: Theme.ambientFrameRate
    }

    SoftShadow {
        anchors.fill: surface
        anchors.margins: -blur
        anchors.topMargin: -blur + 3
        anchors.bottomMargin: -blur - 5
        visible: root.frameMargin > 0
        radius: root.cornerRadius
        blur: root.frameMargin
        color: Qt.rgba(0, 0, 0, 0.5)
    }

    Item {
        id: surface

        anchors.fill: parent
        anchors.margins: root.frameMargin

        AuroraBackground {
            id: background

            anchors.fill: parent
            time: ambientClock.time
            intensity: root.appSettings.backgroundIntensity
            cornerRadius: root.cornerRadius
        }

        TitleBar {
            anchors.left: parent.left
            anchors.right: parent.right
            anchors.top: parent.top
            window: root
            onHideRequested: root.tray.hideWindow()
        }

        PageHost {
            id: pageHost

            anchors.left: parent.left
            anchors.leftMargin: Theme.pageMargin
            anchors.right: parent.right
            anchors.rightMargin: Theme.pageMargin
            anchors.top: parent.top
            anchors.topMargin: Theme.titleBarHeight + 8
            anchors.bottom: nav.top
            anchors.bottomMargin: Theme.spacingM
            horizontal: true

            pages: [
                Component {
                    TimerPage {
                        model: root.timerModel
                        settings: root.appSettings
                        sound: root.sound
                        confirmSheet: sheet
                        onEditingChanged: root.timerEditing = editing
                    }
                },
                Component {
                    AlarmPage {
                        model: root.alarmModel
                        settings: root.appSettings
                        sound: root.sound
                        confirmSheet: sheet
                        onEditingChanged: root.alarmEditing = editing
                    }
                },
                Component {
                    StopwatchPage {
                        stopwatch: root.stopwatch
                    }
                },
                Component {
                    SettingsPage {
                        settings: root.appSettings
                        controller: root.settingsController
                        sound: root.sound
                        tray: root.tray
                        confirmSheet: sheet
                    }
                }
            ]
        }

        BottomNav {
            id: nav

            anchors.left: parent.left
            anchors.leftMargin: Theme.navInset
            anchors.right: parent.right
            anchors.rightMargin: Theme.navInset
            anchors.bottom: parent.bottom
            anchors.bottomMargin: Theme.navInset
            height: Theme.navHeight
            sections: root.sections
            currentIndex: Theme.section
            focus: true
            onActivated: (index, origin) => root.navigate(index, origin)
        }

        PerformanceOverlay {
            anchors.right: parent.right
            anchors.rightMargin: 16
            anchors.top: parent.top
            anchors.topMargin: Theme.titleBarHeight
            visible: root.appSettings.performanceOverlay
            window: root
            ambientActive: root.ambientActive
        }

        ConfirmSheet {
            id: sheet
        }

        ParallelAnimation {
            id: introAnimation

            NumberAnimation { target: surface; property: "opacity"; from: 0; to: 1; duration: Motion.windowIntro; easing.type: Easing.OutCubic }
            NumberAnimation { target: surface; property: "scale"; from: 0.985; to: 1; duration: Motion.windowIntro; easing.type: Easing.OutCubic }
        }
    }

    Shortcut {
        sequences: ["Ctrl+1"]
        onActivated: nav.select(0)
    }
    Shortcut {
        sequences: ["Ctrl+2"]
        onActivated: nav.select(1)
    }
    Shortcut {
        sequences: ["Ctrl+3"]
        onActivated: nav.select(2)
    }
    Shortcut {
        sequences: ["Ctrl+4"]
        onActivated: nav.select(3)
    }
    Shortcut {
        sequences: ["Escape"]
        onActivated: {
            if (sheet.open)
                sheet.close();
            else if (!root.timerEditing && !root.alarmEditing)
                root.tray.hideWindow();
        }
    }

    CompletionWindow {
        completion: root.completion
    }

    Loader {
        active: root.tourDirectory.length > 0
        sourceComponent: DemoTour {
            window: root
            outputDirectory: root.tourDirectory
            host: pageHost
            onNavigateRequested: index => nav.select(index)
        }
    }
}
