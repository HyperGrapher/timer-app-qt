import QtQuick
import TimerTool

// Settings tab. Only the Exit action exists so far; the rest is milestone M10.
PageBase {
    id: page

    required property TrayController tray

    PageHeader {
        id: header

        width: parent.width
        title: qsTr("Settings")
        subtitle: qsTr("TimerTool keeps running in the tray when the window is hidden.")
        opacity: page.reveal(0)
        transform: Translate { y: page.revealShift(0) }
    }

    SecondaryButton {
        anchors.left: parent.left
        anchors.right: parent.right
        anchors.bottom: parent.bottom
        anchors.bottomMargin: Theme.spacingL
        glyph: Icons.power
        text: qsTr("Exit TimerTool")
        opacity: page.reveal(1)
        transform: Translate { y: page.revealShift(1) }
        onClicked: page.tray.requestExit()
    }
}
