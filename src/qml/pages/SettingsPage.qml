import QtQuick
import TimerTool

// Settings tab: launch at startup, default sound, volume, reset and exit.
PageBase {
    id: page

    required property AppSettings settings
    required property SettingsController controller
    required property SoundService sound
    required property TrayController tray
    required property ConfirmSheet confirmSheet

    property string notice: ""

    implicitHeight: column.implicitHeight

    Column {
        id: column

        width: parent.width
        spacing: 16

        PageHeader {
            width: parent.width
            title: qsTr("Settings")
            subtitle: page.notice.length > 0 ? page.notice : qsTr("TimerTool keeps running in the tray when the window is hidden.")
            opacity: page.reveal(0)
            transform: Translate { y: page.revealShift(0) }
        }

        GlassPanel {
            width: parent.width
            height: startupRow.implicitHeight + 24
            opacity: page.reveal(1)
            transform: Translate { y: page.revealShift(1) }

            SettingRow {
                id: startupRow

                anchors.fill: parent
                anchors.margins: 12
                glyph: Icons.rocket
                title: qsTr("Launch at startup")
                description: page.controller.autoStartSupported ? qsTr("Start hidden in the tray when you sign in.")
                                                                : qsTr("Available on Windows only.")

                ToggleSwitch {
                    enabled: page.controller.autoStartSupported
                    checked: page.controller.autoStart
                    onToggled: {
                        if (!page.controller.setAutoStart(checked))
                            page.notice = qsTr("Could not change the Windows startup entry.");
                    }
                }
            }
        }

        GlassPanel {
            width: parent.width
            height: soundColumn.implicitHeight + 32
            opacity: page.reveal(2)
            transform: Translate { y: page.revealShift(2) }

            Column {
                id: soundColumn

                x: 16
                y: 16
                width: parent.width - 32
                spacing: Theme.spacingM

                SoundRow {
                    width: parent.width
                    path: page.settings.defaultSound
                    defaultPath: page.sound.systemDefaultSoundPath()
                    settings: page.settings
                    sound: page.sound
                    onChosen: path => page.settings.defaultSound = path
                }

                WarningBand {
                    width: parent.width
                    visible: page.settings.defaultSound.length > 0 && !page.sound.fileExists(page.settings.defaultSound)
                    text: qsTr("The default sound file is missing. Timers and alarms using it will fall back or stay silent.")
                }

                Text {
                    width: parent.width
                    text: qsTr("New timers and alarms start with this sound. Existing ones keep theirs.")
                    color: Theme.textMuted
                    font.family: Theme.fontFamily
                    font.pixelSize: Theme.fontCaption + 1
                    wrapMode: Text.WordWrap
                }

                Item {
                    width: parent.width
                    height: 36

                    Icon {
                        id: speaker

                        anchors.verticalCenter: parent.verticalCenter
                        glyph: Icons.speaker
                        size: 18
                        color: Theme.accent
                    }
                    StyledSlider {
                        anchors.left: speaker.right
                        anchors.leftMargin: Theme.spacingM
                        anchors.right: volumeText.left
                        anchors.rightMargin: Theme.spacingM
                        anchors.verticalCenter: parent.verticalCenter
                        from: 0
                        to: 100
                        stepSize: 1
                        value: page.settings.volume
                        onMoved: page.settings.volume = Math.round(value)
                        Accessible.name: qsTr("Volume")
                    }
                    Text {
                        id: volumeText

                        anchors.right: parent.right
                        anchors.verticalCenter: parent.verticalCenter
                        width: 44
                        horizontalAlignment: Text.AlignRight
                        text: page.settings.volume + "%"
                        color: Theme.textSecondary
                        font.family: Theme.fontFamily
                        font.pixelSize: Theme.fontBody
                    }
                }
            }
        }

        Row {
            spacing: Theme.spacingS
            opacity: page.reveal(3)
            transform: Translate { y: page.revealShift(3) }

            SecondaryButton {
                glyph: Icons.trash
                text: qsTr("Reset alarms and timers")
                onClicked: page.confirmSheet.ask({
                    title: qsTr("Remove all alarms and timers?"),
                    message: qsTr("This also clears pending notifications. Your settings stay."),
                    confirmText: qsTr("Reset"),
                    danger: true,
                    requiredText: "RESET",
                    accept: () => page.controller.resetSchedulingData()
                })
            }

            SecondaryButton {
                glyph: Icons.power
                text: qsTr("Exit TimerTool")
                onClicked: page.tray.requestExit()
            }
        }
    }
}
