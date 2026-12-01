import QtQuick
import QtQuick.Controls

// Custom title area: drag to move and a Hide button on the right. It sits below the rest
// of the UI, so presses on controls never reach it, while presses on empty space do.
Item {
    id: titleBar

    required property Window window
    signal hideRequested

    implicitHeight: Theme.titleBarHeight

    DragHandler {
        target: null
        grabPermissions: PointerHandler.CanTakeOverFromAnything
        onActiveChanged: if (active) titleBar.window.startSystemMove()
    }

    Text {
        anchors.left: parent.left
        anchors.leftMargin: Theme.pageMargin
        anchors.verticalCenter: parent.verticalCenter
        text: "TimerTool"
        color: Theme.textPrimary
        font.family: Theme.fontFamily
        font.pixelSize: Theme.fontHeading
        font.weight: Font.Bold
        font.letterSpacing: 0.3
    }

    WindowButton {
        anchors.right: parent.right
        anchors.rightMargin: Theme.spacingS + 2
        anchors.verticalCenter: parent.verticalCenter
        glyph: Icons.close
        ToolTip.visible: hovered
        ToolTip.text: qsTr("Hide to tray")
        onClicked: titleBar.hideRequested()
    }
}
