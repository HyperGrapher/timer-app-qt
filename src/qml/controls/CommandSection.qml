import QtQuick
import TimerTool

// The optional program that runs when the item completes. The fields stay visible (and
// dimmed) when it is off, so the editor keeps the same height.
Column {
    id: section

    required property var draft
    required property AppSettings settings
    required property SoundService sound

    signal changed(string key, var value)

    readonly property bool on: draft.commandEnabled === true

    spacing: Theme.spacingS

    Item {
        width: parent.width
        height: 34

        Text {
            anchors.verticalCenter: parent.verticalCenter
            text: qsTr("Run a program when done")
            color: Theme.textPrimary
            font.family: Theme.fontFamily
            font.pixelSize: Theme.fontBody + 1
            font.weight: Font.Medium
        }

        ToggleSwitch {
            anchors.right: parent.right
            anchors.verticalCenter: parent.verticalCenter
            checked: section.on
            onToggled: section.changed("commandEnabled", checked)
        }
    }

    Column {
        width: parent.width
        spacing: Theme.spacingS
        enabled: section.on
        opacity: section.on ? 1.0 : 0.45

        Behavior on opacity { NumberAnimation { duration: Motion.normal } }

        PathField {
            width: parent.width
            text: section.draft.commandTarget
            placeholderText: qsTr(".exe, .bat, .cmd or .ps1 file")
            nameFilters: [qsTr("Programs and scripts (*.exe *.bat *.cmd *.ps1)")]
            title: qsTr("Choose a program or script")
            settings: section.settings
            sound: section.sound
            onEdited: path => section.changed("commandTarget", path)
        }

        GlassField {
            width: parent.width
            text: section.draft.commandArguments
            placeholderText: qsTr("Arguments (optional)")
            onTextEdited: section.changed("commandArguments", text)
        }

        GlassField {
            width: parent.width
            text: section.draft.commandWorkingDirectory
            placeholderText: qsTr("Working directory (optional)")
            onTextEdited: section.changed("commandWorkingDirectory", text)
        }

        Item {
            width: parent.width
            height: 30

            Text {
                anchors.verticalCenter: parent.verticalCenter
                text: qsTr("Show the program's window")
                color: Theme.textSecondary
                font.family: Theme.fontFamily
                font.pixelSize: Theme.fontBody
            }

            ToggleSwitch {
                anchors.right: parent.right
                anchors.verticalCenter: parent.verticalCenter
                checked: section.draft.commandShowWindow === true
                onToggled: section.changed("commandShowWindow", checked)
            }
        }
    }
}
