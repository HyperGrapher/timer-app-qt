import QtQuick

// One alarm in the list: name, time, next occurrence, recurrence and the actions.
GlassCard {
    id: card

    required property int alarmId
    required property string name
    required property bool alarmEnabled
    required property string nextText
    required property string relativeText
    required property string summary
    required property string timeText
    required property bool hasSound
    required property bool hasCommand
    required property string warning

    signal enabledToggled(bool on)
    signal editRequested
    signal deleteRequested

    interactive: false
    implicitHeight: warningBand.visible ? 176 : 150
    opacity: alarmEnabled ? 1.0 : 0.72

    Behavior on opacity { NumberAnimation { duration: Motion.normal } }

    Text {
        x: 16
        y: 12
        width: parent.width - 32 - 60
        text: card.name
        elide: Text.ElideRight
        color: Theme.textPrimary
        font.family: Theme.fontFamily
        font.pixelSize: Theme.fontHeading
        font.weight: Font.DemiBold
    }

    ToggleSwitch {
        anchors.right: parent.right
        anchors.rightMargin: 16
        y: 10
        checked: card.alarmEnabled
        onToggled: card.alarmEnabledToggled(checked)
        Accessible.name: qsTr("Enabled")
    }

    Text {
        x: 16
        y: 34
        text: card.timeText
        color: card.alarmEnabled ? Theme.textPrimary : Theme.textMuted
        font.family: Theme.fontFamily
        font.pixelSize: 40
        font.weight: Font.DemiBold
        font.letterSpacing: -0.5
    }

    Column {
        anchors.right: parent.right
        anchors.rightMargin: 16
        y: 42
        spacing: 2

        Text {
            anchors.right: parent.right
            text: card.relativeText
            color: Theme.accent
            font.family: Theme.fontFamily
            font.pixelSize: Theme.fontBody + 1
            font.weight: Font.DemiBold
            visible: text.length > 0
        }
        Text {
            anchors.right: parent.right
            text: card.nextText
            color: Theme.textSecondary
            font.family: Theme.fontFamily
            font.pixelSize: Theme.fontCaption + 1
        }
    }

    Text {
        x: 16
        y: 86
        text: card.summary + (card.hasSound ? "  ·  " + qsTr("sound") : "")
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
