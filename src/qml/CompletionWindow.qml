import QtQuick
import TimerTool

// The notification shown when a timer or alarm completes. A separate always-on-top window
// that appears without taking keyboard focus, so typing elsewhere is not interrupted. The
// queue shows one completion at a time; Dismiss moves to the next.
Window {
    id: win

    required property CompletionController completion

    readonly property color base: Palettes.moods[Theme.section].base

    width: 360
    height: content.implicitHeight + 2 * Theme.spacingXl
    visible: completion.active
    // A top-level window: it must not follow the (possibly hidden) main window.
    transientParent: null
    title: qsTr("TimerTool")
    flags: Qt.Tool | Qt.FramelessWindowHint | Qt.WindowStaysOnTopHint | Qt.WindowDoesNotAcceptFocus
    color: base

    // Alt+F4 or the system menu dismisses the current completion instead of closing the window.
    onClosing: close => {
        close.accepted = false;
        completion.dismiss();
    }

    onVisibleChanged: {
        if (visible) {
            x = Screen.virtualX + Math.round((Screen.width - width) / 2);
            y = Screen.virtualY + Math.round((Screen.height - height) / 2);
        }
    }

    Rectangle {
        anchors.fill: parent
        gradient: Gradient {
            GradientStop { position: 0; color: Theme.withAlpha(Theme.accent, 0.35) }
            GradientStop { position: 1; color: win.base }
        }
        border.width: 1
        border.color: Theme.withAlpha(Theme.accent, 0.6)
    }

    Column {
        id: content

        x: Theme.spacingXl
        y: Theme.spacingXl
        width: parent.width - 2 * Theme.spacingXl
        spacing: Theme.spacingM

        Row {
            spacing: Theme.spacingM

            Icon {
                id: bell

                anchors.verticalCenter: parent.verticalCenter
                glyph: Icons.bellRinging
                filled: true
                size: 28
                color: Theme.accent
                transformOrigin: Item.Top

                SequentialAnimation on rotation {
                    running: win.visible && win.completion.audioActive && !Motion.reducedMotion
                    loops: Animation.Infinite
                    NumberAnimation { to: 14; duration: 160; easing.type: Easing.InOutSine }
                    NumberAnimation { to: -14; duration: 320; easing.type: Easing.InOutSine }
                    NumberAnimation { to: 0; duration: 160; easing.type: Easing.InOutSine }
                    PauseAnimation { duration: 700 }
                }
            }

            Text {
                anchors.verticalCenter: parent.verticalCenter
                text: win.completion.typeText
                color: Theme.accent
                font.family: Theme.fontFamily
                font.pixelSize: Theme.fontHeading
                font.weight: Font.Bold
                font.letterSpacing: 2
            }
        }

        Text {
            width: parent.width
            text: win.completion.itemName
            color: Theme.textPrimary
            font.family: Theme.fontFamily
            font.pixelSize: 30
            font.weight: Font.Bold
            wrapMode: Text.Wrap
            maximumLineCount: 3
            elide: Text.ElideRight
        }

        Text {
            visible: win.completion.queuedCount > 0
            text: qsTr("+%1 more waiting").arg(win.completion.queuedCount)
            color: Theme.textSecondary
            font.family: Theme.fontFamily
            font.pixelSize: Theme.fontBody + 1
        }

        WarningBand {
            width: parent.width
            visible: win.completion.errorText.length > 0
            text: win.completion.errorText
        }

        Row {
            spacing: Theme.spacingS
            layoutDirection: Qt.RightToLeft
            width: parent.width

            PrimaryButton {
                implicitWidth: 130
                text: qsTr("Dismiss")
                onClicked: win.completion.dismiss()
            }
            SecondaryButton {
                visible: win.completion.audioActive
                glyph: Icons.speaker
                text: qsTr("Silence")
                onClicked: win.completion.silence()
            }
        }
    }
}
