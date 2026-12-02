import QtQuick
import QtQuick.Controls

// Number input for hours, minutes or seconds: type, arrow keys, mouse wheel and +/- buttons.
// Pasting is blocked on purpose, so only deliberate numbers can be entered.
SpinBox {
    id: control

    // Small caption shown under the number, for example "min".
    property string unit: ""

    editable: true
    // Going past either end continues from the other (59 -> 00, 00 -> 59).
    wrap: true
    wheelEnabled: true
    focusPolicy: Qt.StrongFocus
    implicitWidth: 112
    implicitHeight: 50
    textFromValue: value => String(value).padStart(2, "0")
    valueFromText: text => parseInt(text, 10) || 0
    opacity: enabled ? 1.0 : 0.45
    // The +/- buttons are overlays, so the content is centered in the whole box.
    padding: 0
    leftPadding: 0
    rightPadding: 0
    topPadding: 0
    bottomPadding: 0

    background: Rectangle {
        radius: Theme.radiusControl
        color: Theme.glassTint
        border.width: control.activeFocus ? 2 : 1
        border.color: control.activeFocus ? Theme.withAlpha(Theme.accent, 0.9) : Theme.glassStroke

        Behavior on border.color { ColorAnimation { duration: Motion.fast } }
    }

    contentItem: Column {
        anchors.verticalCenter: parent.verticalCenter
        anchors.verticalCenterOffset: 3
        width: control.width
        spacing: -2

        TextInput {
            x: 32
            width: control.width - 2 * 32
            text: control.displayText
            color: Theme.textPrimary
            selectionColor: Theme.withAlpha(Theme.accent, 0.5)
            font.family: Theme.fontFamily
            font.pixelSize: 22
            font.weight: Font.DemiBold
            horizontalAlignment: Qt.AlignHCenter
            readOnly: !control.editable
            selectByMouse: true
            validator: IntValidator { bottom: control.from; top: control.to }
            inputMethodHints: Qt.ImhDigitsOnly
            Keys.onPressed: event => {
                const isPaste = event.matches(StandardKey.Paste)
                                || (event.key === Qt.Key_Insert && (event.modifiers & Qt.ShiftModifier));
                if (isPaste)
                    event.accepted = true;
            }
        }

        Text {
            x: 32
            width: control.width - 2 * 32
            text: control.unit
            color: Theme.textMuted
            font.family: Theme.fontFamily
            font.pixelSize: Theme.fontCaption
            horizontalAlignment: Text.AlignHCenter
            visible: text.length > 0
        }
    }

    up.indicator: Item {
        x: control.width - width
        width: 32
        height: control.height

        Icon {
            anchors.centerIn: parent
            glyph: Icons.plus
            size: 15
            color: control.up.pressed || control.up.hovered ? Theme.accent : Theme.textSecondary
        }
    }

    down.indicator: Item {
        width: 32
        height: control.height

        Icon {
            anchors.centerIn: parent
            glyph: Icons.minus
            size: 15
            color: control.down.pressed || control.down.hovered ? Theme.accent : Theme.textSecondary
        }
    }
}
