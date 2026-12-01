import QtQuick

// One timer in the list: name, state, remaining time with a progress ring, details and the
// four actions (pause/resume, restart, edit, delete).
GlassCard {
    id: card

    required property int timerId
    required property string name
    required property int timerState // 0 running, 1 paused, 2 completed
    required property string remainingText
    required property string durationText
    required property real progress
    required property bool hasSound
    required property bool hasCommand
    required property string warning

    signal pauseResumeRequested
    signal restartRequested
    signal editRequested
    signal deleteRequested

    readonly property color stateColor: timerState === 0 ? Theme.accent : timerState === 1 ? Theme.warning : Theme.textMuted
    readonly property string stateName: timerState === 0 ? qsTr("RUNNING") : timerState === 1 ? qsTr("PAUSED") : qsTr("DONE")

    interactive: false
    implicitHeight: warningBand.visible ? 176 : 150

    Text {
        id: nameLabel

        x: 16
        y: 12
        width: parent.width - 32 - 90
        text: card.name
        elide: Text.ElideRight
        color: Theme.textPrimary
        font.family: Theme.fontFamily
        font.pixelSize: Theme.fontHeading
        font.weight: Font.DemiBold
    }

    Text {
        anchors.right: parent.right
        anchors.rightMargin: 16
        y: 14
        text: card.stateName
        color: card.stateColor
        font.family: Theme.fontFamily
        font.pixelSize: Theme.fontCaption
        font.weight: Font.Bold
        font.letterSpacing: 1.2

        Behavior on color { ColorAnimation { duration: Motion.normal } }
    }

    Text {
        x: 16
        y: 34
        text: card.remainingText
        color: card.timerState === 2 ? Theme.textMuted : Theme.textPrimary
        font.family: Theme.fontFamily
        font.pixelSize: 40
        font.weight: Font.DemiBold
        font.letterSpacing: -0.5
    }

    ProgressRing {
        anchors.right: parent.right
        anchors.rightMargin: 16
        y: 36
        width: 54
        height: 54
        thickness: 6
        value: card.timerState === 2 ? 0 : card.progress
        glow: card.timerState === 0 ? 1 : 0
        label: ""
    }

    Text {
        x: 16
        y: 86
        text: qsTr("Set for %1").arg(card.durationText) + (card.hasSound ? "  ·  " + qsTr("sound") : "")
              + (card.hasCommand ? "  ·  " + qsTr("program") : "")
        color: Theme.textMuted
        font.family: Theme.fontFamily
        font.pixelSize: Theme.fontCaption + 1
    }

    WarningBand {
        id: warningBand

        x: 16
        y: 106
        width: parent.width - 32
        text: card.warning
        visible: card.warning.length > 0
    }

    Row {
        x: 16
        anchors.bottom: parent.bottom
        anchors.bottomMargin: 12
        spacing: Theme.spacingS

        IconButton {
            glyph: card.timerState === 0 ? Icons.pause : Icons.play
            text: card.timerState === 0 ? qsTr("Pause") : card.timerState === 1 ? qsTr("Resume") : qsTr("Start")
            onClicked: card.pauseResumeRequested()
        }
        IconButton {
            glyph: Icons.reset
            text: qsTr("Restart")
            onClicked: card.restartRequested()
        }
        IconButton {
            glyph: Icons.pencil
            text: qsTr("Edit")
            onClicked: card.editRequested()
        }
        IconButton {
            glyph: Icons.trash
            text: qsTr("Delete")
            danger: true
            onClicked: card.deleteRequested()
        }
    }
}
