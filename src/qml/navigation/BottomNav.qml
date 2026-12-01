import QtQuick
import QtQuick.Controls

// Bottom tab bar: icon over label, count badge, and the liquid selection pill sliding
// under the active tab. Left/Right move between tabs. "activated" carries the icon center
// (in this item's coordinates) so the background can spread the new mood from it.
FocusScope {
    id: nav

    // Each entry: { title, glyph, badge } (badge = count, 0 hides it)
    property var sections: []
    property int currentIndex: 0

    signal activated(int index, point origin)

    readonly property real slotWidth: (width - 2 * inset) / Math.max(1, sections.length)
    readonly property real inset: 6

    function originFor(index) {
        return Qt.point(inset + slotWidth * (index + 0.5), height * 0.4);
    }

    function select(index) {
        if (index >= 0 && index < sections.length)
            activated(index, originFor(index));
    }

    function slotStart(index) {
        return inset + index * slotWidth;
    }

    onCurrentIndexChanged: indicator.moveTo(slotStart(currentIndex), slotStart(currentIndex) + slotWidth)
    onSlotWidthChanged: indicator.jumpTo(slotStart(currentIndex), slotStart(currentIndex) + slotWidth)

    Keys.onLeftPressed: select(currentIndex - 1)
    Keys.onRightPressed: select(currentIndex + 1)

    GlassPanel {
        anchors.fill: parent
        tintStrength: 1
        radius: Theme.radiusPanel
    }

    Item {
        anchors.fill: parent
        anchors.topMargin: nav.inset
        anchors.bottomMargin: nav.inset

        LiquidIndicator {
            id: indicator

            horizontal: true
        }

        Repeater {
            model: nav.sections

            delegate: AbstractButton {
                id: tab

                required property int index
                required property var modelData
                readonly property bool selected: index === nav.currentIndex

                x: nav.slotStart(index)
                width: nav.slotWidth
                height: parent.height
                hoverEnabled: true
                focusPolicy: Qt.TabFocus
                scale: down ? 0.96 : 1.0
                text: modelData.title
                Accessible.name: modelData.title
                onClicked: nav.select(index)
                onSelectedChanged: if (selected) popAnimation.restart()

                Behavior on scale { NumberAnimation { duration: Motion.fast; easing.type: Easing.OutCubic } }

                background: Rectangle {
                    radius: 12
                    color: tab.hovered && !tab.selected ? Theme.glassFillHover : "transparent"
                    border.width: tab.visualFocus ? 2 : 0
                    border.color: Theme.withAlpha(Theme.accent, 0.9)
                }

                contentItem: Column {
                    spacing: 2

                    Item {
                        width: parent.width
                        height: 24

                        Icon {
                            id: tabIcon

                            anchors.centerIn: parent
                            glyph: tab.modelData.glyph
                            size: 22
                            filled: tab.selected
                            color: tab.selected ? Theme.accent : Theme.textSecondary

                            Behavior on color { ColorAnimation { duration: Motion.normal } }
                        }

                        Rectangle {
                            visible: tab.modelData.badge > 0
                            x: tabIcon.x + tabIcon.width - 4
                            y: -2
                            width: Math.max(16, badgeText.implicitWidth + 8)
                            height: 16
                            radius: 8
                            color: Theme.accent

                            Text {
                                id: badgeText

                                anchors.centerIn: parent
                                text: tab.modelData.badge
                                color: "#160B24"
                                font.family: Theme.fontFamily
                                font.pixelSize: 10
                                font.weight: Font.Bold
                            }
                        }
                    }

                    Text {
                        width: parent.width
                        text: tab.modelData.title
                        horizontalAlignment: Text.AlignHCenter
                        color: tab.selected || tab.hovered ? Theme.textPrimary : Theme.textSecondary
                        font.family: Theme.fontFamily
                        font.pixelSize: Theme.fontCaption + 1
                        font.weight: tab.selected ? Font.DemiBold : Font.Medium

                        Behavior on color { ColorAnimation { duration: Motion.fast } }
                    }
                }

                SequentialAnimation {
                    id: popAnimation

                    NumberAnimation { target: tabIcon; property: "scale"; to: 1.2; duration: 110; easing.type: Easing.OutQuad }
                    NumberAnimation { target: tabIcon; property: "scale"; to: 1.0; duration: 260; easing.type: Easing.OutBack }
                }
            }
        }
    }
}
