import QtQuick

// Red notice shown on a card when its sound is missing or its program failed.
Rectangle {
    id: band

    property alias text: label.text

    implicitHeight: label.implicitHeight + 12
    radius: Theme.radiusSmall
    color: Theme.withAlpha(Theme.danger, 0.16)
    border.width: 1
    border.color: Theme.withAlpha(Theme.danger, 0.4)

    Text {
        id: label

        anchors.left: parent.left
        anchors.right: parent.right
        anchors.margins: 10
        anchors.verticalCenter: parent.verticalCenter
        color: Theme.danger
        font.family: Theme.fontFamily
        font.pixelSize: Theme.fontCaption + 1
        font.weight: Font.Medium
        wrapMode: Text.WordWrap
    }
}
