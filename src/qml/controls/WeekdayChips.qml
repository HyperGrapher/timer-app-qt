import QtQuick

// Seven toggle buttons, Sunday first (bit 0 = Sunday), edited as one bit mask.
Row {
    id: chips

    property int mask: 0
    readonly property var names: [qsTr("Sun"), qsTr("Mon"), qsTr("Tue"), qsTr("Wed"), qsTr("Thu"), qsTr("Fri"), qsTr("Sat")]

    signal toggled(int newMask)

    spacing: 6

    Repeater {
        model: 7

        delegate: Rectangle {
            id: chip

            required property int index
            readonly property bool on: (chips.mask & (1 << index)) !== 0

            width: (chips.width - 6 * chips.spacing) / 7
            height: 38
            radius: Theme.radiusControl
            color: on ? Theme.withAlpha(Theme.accent, 0.3) : tap.pressed ? Theme.glassFillPressed
                   : hover.hovered ? Theme.glassFillHover : Theme.glassFill
            border.width: activeFocus ? 2 : 1
            border.color: activeFocus ? Theme.withAlpha(Theme.accent, 0.9)
                          : on ? Theme.withAlpha(Theme.accent, 0.7) : Theme.glassStroke
            activeFocusOnTab: true
            Accessible.role: Accessible.CheckBox
            Accessible.name: chips.names[index]
            Accessible.checked: on

            Behavior on color { ColorAnimation { duration: Motion.fast } }

            Keys.onSpacePressed: chips.toggled(chips.mask ^ (1 << index))
            Keys.onReturnPressed: chips.toggled(chips.mask ^ (1 << index))

            Text {
                anchors.centerIn: parent
                text: chips.names[chip.index]
                color: chip.on ? Theme.textPrimary : Theme.textSecondary
                font.family: Theme.fontFamily
                font.pixelSize: Theme.fontCaption + 1
                font.weight: chip.on ? Font.DemiBold : Font.Medium
            }

            HoverHandler { id: hover }
            TapHandler {
                id: tap

                onTapped: chips.toggled(chips.mask ^ (1 << chip.index))
            }
        }
    }
}
