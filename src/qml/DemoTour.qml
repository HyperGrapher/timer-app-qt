import QtQuick

// Automated tour used for verification (--tour <dir>): visits every tab, saves
// screenshots (also one mid-transition), then hammers the navigation with rapid switching
// and checks that exactly one page ends up fully visible. Prints a result line and quits.
Item {
    id: tour

    required property Window window
    required property string outputDirectory
    required property Item host

    signal navigateRequested(int index)

    property int stepIndex: 0
    property int stressSwitches: 0
    readonly property int stressTotal: 40
    readonly property var stressPattern: [1, 3, 0, 2, 3, 1, 2, 0]

    readonly property var sampleCommand: ({ commandEnabled: false, commandTarget: "", commandArguments: "",
                                            commandWorkingDirectory: "", commandShowWindow: false })

    function addTimer(name, minutes, seconds) {
        const draft = Object.assign({ id: 0, name: name, hours: 0, minutes: minutes, seconds: seconds,
                                      soundPath: "" }, sampleCommand);
        console.log("TOUR add timer", name, window.timerModel.save(draft) || "ok");
    }

    function addAlarm(name, hour, mode, mask) {
        const draft = Object.assign({ id: 0, name: name, hour: hour, minute: 30, second: 0, mode: mode,
                                      year: 2030, month: 1, day: 1, weekdayMask: mask, soundPath: "" },
                                    sampleCommand);
        console.log("TOUR add alarm", name, window.alarmModel.save(draft) || "ok");
    }

    readonly property var steps: [
        { wait: 1400, run: () => capture("01-timer-empty") },
        { wait: 0, run: () => { addTimer("Tea", 3, 0); addTimer("Pasta", 12, 30); } },
        { wait: 0, run: () => window.timerModel.pauseOrResume(window.timerModel.draft(2).id) },
        { wait: 1200, run: () => capture("02-timer-list") },
        { wait: 0, run: () => host.pageItem(0).openNew() },
        { wait: 900, run: () => capture("03-timer-editor") },
        { wait: 0, run: () => host.pageItem(0).setField("commandEnabled", true) },
        { wait: 900, run: () => capture("03b-timer-editor-command") },
        { wait: 0, run: () => host.pageItem(0).discardDraft() },
        { wait: 0, run: () => navigateRequested(1) },
        { wait: 120, run: () => capture("04-transition-to-alarm") },
        { wait: 0, run: () => { addAlarm("Wake up", 7, 2, 62); addAlarm("Meeting", 14, 0, 0); } },
        { wait: 1300, run: () => capture("05-alarm-list") },
        { wait: 0, run: () => host.pageItem(1).openNew() },
        { wait: 0, run: () => host.pageItem(1).setField("mode", 2) },
        { wait: 900, run: () => capture("06-alarm-editor") },
        { wait: 0, run: () => host.pageItem(1).setField("commandEnabled", true) },
        { wait: 900, run: () => capture("06b-alarm-editor-command") },
        { wait: 0, run: () => host.pageItem(1).discardDraft() },
        { wait: 0, run: () => navigateRequested(2) },
        { wait: 400, run: () => window.stopwatch.startOrPause() },
        { wait: 700, run: () => window.stopwatch.lap() },
        { wait: 900, run: () => window.stopwatch.lap() },
        { wait: 900, run: () => capture("07-stopwatch") },
        { wait: 0, run: () => navigateRequested(3) },
        { wait: 1300, run: () => capture("08-settings") },
        { wait: 0, run: () => startStress() }
    ]

    function capture(name) {
        const path = outputDirectory + "/" + name + ".png";
        window.contentItem.grabToImage(result => {
            if (result.saveToFile(path))
                console.log("TOUR saved", path);
            else
                console.warn("TOUR could not save", path);
        });
    }

    function runNextStep() {
        if (stepIndex >= steps.length)
            return;
        const step = steps[stepIndex];
        stepIndex += 1;
        stepTimer.interval = Math.max(1, step.wait);
        stepTimer.action = step.run;
        stepTimer.start();
    }

    function startStress() {
        stressTimer.start();
    }

    function finishStress() {
        const expected = stressPattern[(stressTotal - 1) % stressPattern.length];
        const presences = host.presences();
        let ok = host.currentIndex === expected;
        for (let i = 0; i < presences.length; ++i) {
            const target = i === expected ? 1 : 0;
            if (Math.abs(presences[i] - target) > 0.001)
                ok = false;
        }
        console.log("TOUR stress", ok ? "OK" : "FAILED", "current", host.currentIndex,
                    "expected", expected, "presences", JSON.stringify(presences));
        capture("09-after-rapid-switching");
        quitTimer.start();
    }

    Component.onCompleted: runNextStep()

    Timer {
        id: stepTimer

        property var action: null

        onTriggered: {
            action();
            tour.runNextStep();
        }
    }

    // Faster than any transition, so animations are always interrupted mid-way.
    Timer {
        id: stressTimer

        interval: 50
        repeat: true
        onTriggered: {
            tour.navigateRequested(tour.stressPattern[tour.stressSwitches % tour.stressPattern.length]);
            tour.stressSwitches += 1;
            if (tour.stressSwitches >= tour.stressTotal) {
                stop();
                settleTimer.start();
            }
        }
    }

    Timer {
        id: settleTimer

        interval: 1500
        onTriggered: tour.finishStress()
    }

    Timer {
        id: quitTimer

        interval: 800
        onTriggered: Qt.quit()
    }
}
