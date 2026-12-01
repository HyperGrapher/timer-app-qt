import QtQuick
import QtQuick.Controls

// Small square button with only an icon. "text" is the tooltip and the accessible name.
AbstractButton {
    id: control

    property string glyph: Icons.plus
    property bool danger: false

    implicitWidth: 40
    implicitHeight: 36
    hoverEnabled: true
    focusPolicy: Qt.StrongFocus
    scale: down ? 0.94 : 1.0
    opacity: enabled ? 1.0 : 0.4
    Accessible.name: text
    ToolTip.visible: hovered && text.length > 0
    ToolTip.delay: 500
    ToolTip.text: text

    Behavior on scale { NumberAnimation { duration: Motion.fast; easing.type: Easing.OutCubic } }

    background: Rectangle {
        radius: Theme.radiusSmall + 2
        color: control.down ? Theme.glassFillPressed : control.hovered ? Theme.glassFillHover : Theme.glassFill
        border.width: control.visualFocus ? 2 : 1
        border.color: control.visualFocus ? Theme.withAlpha(Theme.accent, 0.9)
                      : control.hovered ? Theme.withAlpha(control.danger ? Theme.danger : Theme.accent, 0.6)
                      : Theme.glassStroke

        Behavior on color { ColorAnimation { duration: Motion.fast } }
    }

    contentItem: Icon {
        glyph: control.glyph
        size: 17
        color: control.danger && control.hovered ? Theme.danger
               : control.hovered ? Theme.accent : Theme.textSecondary

        Behavior on color { ColorAnimation { duration: Motion.fast } }
    }
}
