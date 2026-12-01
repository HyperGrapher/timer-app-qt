import QtQuick
import QtQuick.Controls
import TimerTool

// Stopwatch tab: big elapsed time, Start/Pause/Resume, Lap, Reset and the lap list (newest
// first). The lap list has a fixed height and scrolls, so the window never changes size.
PageBase {
    id: page

    required property StopwatchController stopwatch

    readonly property bool running: stopwatch.state === StopwatchController.Running
    readonly property string stateName: stopwatch.state === StopwatchController.Running ? qsTr("RUNNING")
                                       : stopwatch.state === StopwatchController.Paused ? qsTr("PAUSED") : qsTr("READY")
    readonly property color stateColor: stopwatch.state === StopwatchController.Running ? Theme.accent
                                       : stopwatch.state === StopwatchController.Paused ? Theme.warning : Theme.textMuted

    implicitHeight: header.implicitHeight + 24 + 150 + 16 + 46 + 16 + 260

    PageHeader {
        id: header

        width: parent.width
        title: qsTr("Stopwatch")
        subtitle: qsTr("Counts from a precise clock; laps show split and total time.")
        opacity: page.reveal(0)
        transform: Translate { y: page.revealShift(0) }
    }

    GlassCard {
        id: display

        anchors.top: header.bottom
        anchors.topMargin: 24
        width: parent.width
        height: 150
        interactive: false
        opacity: page.reveal(1)
        transform: Translate { y: page.revealShift(1) }

        Text {
            anchors.horizontalCenter: parent.horizontalCenter
            y: 22
            text: page.stateName
            color: page.stateColor
            font.family: Theme.fontFamily
            font.pixelSize: Theme.fontCaption
            font.weight: Font.Bold
            font.letterSpacing: 1.4

            Behavior on color { ColorAnimation { duration: Motion.normal } }
        }

        Text {
            anchors.centerIn: parent
            text: page.stopwatch.elapsedText
            color: Theme.textPrimary
            font.family: Theme.fontFamily
            font.pixelSize: 44
            font.weight: Font.DemiBold
            font.letterSpacing: -0.5
        }
    }

    Row {
        id: buttons

        anchors.top: display.bottom
        anchors.topMargin: 16
        spacing: Theme.spacingS
        opacity: page.reveal(2)
        transform: Translate { y: page.revealShift(2) }

        PrimaryButton {
            implicitWidth: 130
            glyph: page.running ? Icons.pause : Icons.play
            text: page.running ? qsTr("Pause") : page.stopwatch.state === StopwatchController.Paused ? qsTr("Resume") : qsTr("Start")
            onClicked: page.stopwatch.startOrPause()
        }
        SecondaryButton {
            implicitHeight: 44
            implicitWidth: 100
            text: qsTr("Lap")
            enabled: page.running
            onClicked: page.stopwatch.lap()
        }
        SecondaryButton {
            implicitHeight: 44
            implicitWidth: 100
            text: qsTr("Reset")
            enabled: page.stopwatch.state !== StopwatchController.Ready
            onClicked: page.stopwatch.reset()
        }
    }

    GlassPanel {
        anchors.top: buttons.bottom
        anchors.topMargin: 16
        width: parent.width
        height: 260
        opacity: page.reveal(3)
        transform: Translate { y: page.revealShift(3) }

        Row {
            id: lapHeader

            x: 16
            y: 10
            height: 22
            spacing: 0

            Repeater {
                model: [qsTr("Lap"), qsTr("Split"), qsTr("Total")]

                delegate: Text {
                    required property int index
                    required property string modelData

                    width: index === 0 ? 50 : (lapList.width - 32 - 50) / 2
                    text: modelData
                    color: Theme.textMuted
                    font.family: Theme.fontFamily
                    font.pixelSize: Theme.fontCaption
                    font.weight: Font.DemiBold
                    font.letterSpacing: 1
                }
            }
        }

        ListView {
            id: lapList

            anchors.fill: parent
            anchors.topMargin: 36
            anchors.bottomMargin: 8
            anchors.leftMargin: 16
            anchors.rightMargin: 16
            clip: true
            model: page.stopwatch.laps
            boundsBehavior: Flickable.StopAtBounds
            ScrollBar.vertical: ScrollBar { policy: ScrollBar.AsNeeded }

            delegate: Row {
                required property var modelData

                width: ListView.view.width
                height: 30

                Text {
                    width: 50
                    height: parent.height
                    verticalAlignment: Text.AlignVCenter
                    text: modelData.number
                    color: Theme.textSecondary
                    font.family: Theme.fontFamily
                    font.pixelSize: Theme.fontBody
                }
                Text {
                    width: (parent.width - 50) / 2
                    height: parent.height
                    verticalAlignment: Text.AlignVCenter
                    text: modelData.split
                    color: Theme.textPrimary
                    font.family: Theme.fontFamily
                    font.pixelSize: Theme.fontBody
                }
                Text {
                    width: (parent.width - 50) / 2
                    height: parent.height
                    verticalAlignment: Text.AlignVCenter
                    text: modelData.total
                    color: Theme.textSecondary
                    font.family: Theme.fontFamily
                    font.pixelSize: Theme.fontBody
                }
            }

            Text {
                anchors.centerIn: parent
                visible: lapList.count === 0
                text: qsTr("No laps yet")
                color: Theme.textMuted
                font.family: Theme.fontFamily
                font.pixelSize: Theme.fontBody
            }
        }
    }
}
